#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Per-cell colour histogram over the colours present in the image. */
typedef struct {
    int gsize, ncell, gp;
    int present[ZXN_MAX_GRID];
    double *hp; /* ncell x gp, row-major */
} bank_hist_t;

static void bank_hist_free(bank_hist_t *h)
{
    free(h->hp);
    h->hp = NULL;
}

static int bank_hist_build(const zxn_image_t *img, int mode_8x1, int bits, bank_hist_t *out)
{
    out->hp = NULL;
    out->gsize = zxn_grid_size(bits);
    out->ncell = mode_8x1 ? img->h * 32 : (img->h / 8) * 32;
    out->gp = 0;
    if (out->ncell <= 0)
        return -1;
    size_t npx = (size_t)img->w * (size_t)img->h;
    int *gidx = malloc(npx * sizeof(*gidx));
    double *full = malloc((size_t)out->ncell * (size_t)out->gsize * sizeof(*full));
    if (!gidx || !full) {
        free(gidx);
        free(full);
        return -1;
    }
    zxn_grid_index_image(img, bits, gidx);
    zxn_cell_histograms(gidx, img->w, img->h, mode_8x1, out->gsize, full, &out->ncell);
    free(gidx);
    int gp = 0;
    for (int g = 0; g < out->gsize; g++) {
        double sum = 0.0;
        for (int c = 0; c < out->ncell; c++)
            sum += full[(size_t)c * (size_t)out->gsize + (size_t)g];
        if (sum > 0.0)
            out->present[gp++] = g;
    }
    if (gp == 0) {
        free(full);
        return -1;
    }
    out->hp = malloc((size_t)out->ncell * (size_t)gp * sizeof(*out->hp));
    if (!out->hp) {
        free(full);
        return -1;
    }
    for (int c = 0; c < out->ncell; c++)
        for (int p = 0; p < gp; p++)
            out->hp[(size_t)c * (size_t)gp + (size_t)p] =
                full[(size_t)c * (size_t)out->gsize + (size_t)out->present[p]];
    out->gp = gp;
    free(full);
    return 0;
}

static double mix_cost(double pa, double pb, double ab, double beta, int dither)
{
    if (!dither)
        return pa < pb ? pa : pb;
    double dot = (pa + ab - pb) * 0.5;
    double t = 0.0;
    if (ab > 0.0) {
        t = dot / ab;
        if (t < 0.0) t = 0.0;
        else if (t > 1.0) t = 1.0;
    }
    double d2 = pa - 2.0 * t * dot + t * t * ab;
    if (beta != 0.0)
        d2 += beta * t * (1.0 - t) * ab;
    return d2;
}

static void fit_size(int *bank, int len, int size, int fill)
{
    if (len > size) len = size;
    for (int i = len; i < size; i++)
        bank[i] = fill;
}

static int find_int(const int *arr, int n, int v)
{
    for (int i = 0; i < n; i++)
        if (arr[i] == v)
            return 1;
    return 0;
}

/* Weighted k-means over colour indices with medoid updates (always valid
 * colour indices). Centers are returned in centers_out; returns count. */
static int kmeans_idx(const double *d, int gp, const double *w, int k,
                      zxn_rng_t *rng, const unsigned char *allowed, int iters,
                      const int *init_centers, int init_n, int *centers_out)
{
    int centers[ZXN_MAX_GRID], nc = 0;
    int n_allowed = 0;
    for (int i = 0; i < gp; i++)
        if (allowed[i]) n_allowed++;
    if (k > n_allowed) k = n_allowed;
    if (k > gp) k = gp;
    if (k <= 0)
        return 0;

    if (init_centers && init_n > 0) {
        int lim = init_n < k ? init_n : k;
        for (int i = 0; i < lim; i++) {
            int c = init_centers[i];
            if (!find_int(centers, nc, c))
                centers[nc++] = c;
        }
    }
    double dmin[ZXN_MAX_GRID];
    for (int i = 0; i < gp; i++) dmin[i] = DBL_MAX;
    if (nc == 0) {
        double total = 0.0;
        double prob[ZXN_MAX_GRID];
        for (int i = 0; i < gp; i++) {
            prob[i] = allowed[i] ? w[i] : 0.0;
            total += prob[i];
        }
        int first;
        if (total > 0.0) {
            for (int i = 0; i < gp; i++) prob[i] /= total;
            first = zxn_rng_weighted(rng, prob, gp);
        } else {
            /* uniform over allowed */
            int pool[ZXN_MAX_GRID], np = 0;
            for (int i = 0; i < gp; i++)
                if (allowed[i]) pool[np++] = i;
            first = pool[zxn_rng_below(rng, np)];
        }
        centers[nc++] = first;
        for (int i = 0; i < gp; i++)
            dmin[i] = d[(size_t)i * (size_t)gp + (size_t)first];
    } else {
        for (int i = 0; i < gp; i++) {
            double mn = DBL_MAX;
            for (int c = 0; c < nc; c++) {
                double dd = d[(size_t)i * (size_t)gp + (size_t)centers[c]];
                if (dd < mn) mn = dd;
            }
            dmin[i] = mn;
        }
    }
    while (nc < k) {
        double prob[ZXN_MAX_GRID];
        double total = 0.0;
        for (int i = 0; i < gp; i++) {
            prob[i] = allowed[i] ? w[i] * dmin[i] : 0.0;
            total += prob[i];
        }
        if (total <= 0.0)
            break;
        for (int i = 0; i < gp; i++) prob[i] /= total;
        int nxt = zxn_rng_weighted(rng, prob, gp);
        if (nxt < 0) break;
        if (find_int(centers, nc, nxt)) {
            dmin[nxt] = 0.0;
            continue;
        }
        centers[nc++] = nxt;
        for (int i = 0; i < gp; i++) {
            double dd = d[(size_t)i * (size_t)gp + (size_t)nxt];
            if (dd < dmin[i]) dmin[i] = dd;
        }
    }
    for (int it = 0; it < iters; it++) {
        int assign[ZXN_MAX_GRID];
        for (int i = 0; i < gp; i++) {
            int best = 0;
            double bd = d[(size_t)i * (size_t)gp + (size_t)centers[0]];
            for (int c = 1; c < nc; c++) {
                double dd = d[(size_t)i * (size_t)gp + (size_t)centers[c]];
                if (dd < bd) { bd = dd; best = c; }
            }
            assign[i] = best;
        }
        int newc[ZXN_MAX_GRID];
        memcpy(newc, centers, sizeof(int) * (size_t)nc);
        for (int c = 0; c < nc; c++) {
            double cost[ZXN_MAX_GRID];
            int any = 0;
            for (int gg = 0; gg < gp; gg++) cost[gg] = 0.0;
            for (int i = 0; i < gp; i++) {
                if (assign[i] != c || w[i] <= 0.0)
                    continue;
                any = 1;
                const double *row = d + (size_t)i * (size_t)gp;
                for (int gg = 0; gg < gp; gg++)
                    cost[gg] += w[i] * row[gg];
            }
            if (!any)
                continue;
            int best = 0;
            double bd = DBL_MAX;
            for (int gg = 0; gg < gp; gg++) {
                if (!allowed[gg]) continue;
                if (cost[gg] < bd) { bd = cost[gg]; best = gg; }
            }
            newc[c] = best;
        }
        int same = 1;
        for (int c = 0; c < nc; c++)
            if (newc[c] != centers[c]) { same = 0; break; }
        memcpy(centers, newc, sizeof(int) * (size_t)nc);
        if (same) break;
    }
    for (int c = 0; c < nc; c++)
        centers_out[c] = centers[c];
    return nc;
}

/* Pixel-level bank solver (pixel / independent methods). */
static void assign_pairs_cost(const double *hp, int ncell, int gp, const double *d,
                              const int *ink, int ni, const int *pap, int np,
                              double beta, int dither,
                              int *ai, int *ap, double *total,
                              double *s_out, double *best_pair_g)
{
    int npairs = ni * np;
    for (int g = 0; g < gp; g++) {
        double *sg = s_out + (size_t)g * (size_t)npairs;
        for (int i = 0; i < ni; i++) {
            for (int p = 0; p < np; p++) {
                double pa = d[(size_t)g * (size_t)gp + (size_t)ink[i]];
                double pb = d[(size_t)g * (size_t)gp + (size_t)pap[p]];
                double ab = d[(size_t)ink[i] * (size_t)gp + (size_t)pap[p]];
                double val = mix_cost(pa, pb, ab, beta, dither);
                sg[i * np + p] = val;
                if (i == 0 && p == 0) best_pair_g[g] = val;
                else if (val < best_pair_g[g]) best_pair_g[g] = val;
            }
        }
    }
    double tot = 0.0;
    double cell_cost[512];
    if (npairs > 512) npairs = 512;
    for (int c = 0; c < ncell; c++) {
        for (int k = 0; k < npairs; k++) cell_cost[k] = 0.0;
        const double *hrow = hp + (size_t)c * (size_t)gp;
        for (int g = 0; g < gp; g++) {
            double cnt = hrow[g];
            if (cnt == 0.0) continue;
            const double *sg = s_out + (size_t)g * (size_t)(ni * np);
            for (int k = 0; k < npairs; k++)
                cell_cost[k] += cnt * sg[k];
        }
        int best = 0;
        for (int k = 1; k < npairs; k++)
            if (cell_cost[k] < cell_cost[best]) best = k;
        ai[c] = best / np;
        ap[c] = best % np;
        tot += cell_cost[best];
    }
    *total = tot;
}

static double best_color_for_aggregate(const double *hagg, int nused, int gp,
                                       const double *d, const int *pc, const int *cand,
                                       int ncand, double beta, int dither)
{
    double best_cost = DBL_MAX;
    int best = cand[0];
    for (int ci = 0; ci < ncand; ci++) {
        int c = cand[ci];
        double cost = 0.0;
        for (int u = 0; u < nused; u++) {
            int p = pc[u];
            double ab = d[(size_t)c * (size_t)gp + (size_t)p];
            const double *hu = hagg + (size_t)u * (size_t)gp;
            for (int g = 0; g < gp; g++) {
                double cnt = hu[g];
                if (cnt == 0.0) continue;
                double pa = d[(size_t)g * (size_t)gp + (size_t)c];
                double pb = d[(size_t)g * (size_t)gp + (size_t)p];
                cost += cnt * mix_cost(pa, pb, ab, beta, dither);
            }
        }
        if (cost < best_cost) {
            best_cost = cost;
            best = c;
        }
    }
    return best;
}

static void reseed_empty(int *bank, int nbank, const int *a_bank, int ncell,
                         const double *served, int gp, const unsigned char *allowed)
{
    int counts[ZXN_MAX_GRID];
    for (int i = 0; i < nbank; i++) counts[i] = 0;
    for (int c = 0; c < ncell; c++)
        if (a_bank[c] >= 0 && a_bank[c] < nbank)
            counts[a_bank[c]]++;
    int order[ZXN_MAX_GRID];
    for (int g = 0; g < gp; g++) order[g] = g;
    for (int i = 1; i < gp; i++) {
        int cur = order[i];
        int j = i;
        while (j > 0 && served[order[j - 1]] < served[cur]) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = cur;
    }
    unsigned char used[ZXN_MAX_GRID];
    memset(used, 0, sizeof(used));
    for (int i = 0; i < nbank; i++)
        used[bank[i]] = 1;
    for (int s = 0; s < nbank; s++) {
        if (counts[s] != 0) continue;
        for (int j = 0; j < gp; j++) {
            int g = order[j];
            if (allowed[g] && !used[g]) {
                bank[s] = g;
                used[g] = 1;
                break;
            }
        }
    }
}

static int update_bank(const double *hp, int ncell, int gp, const double *d,
                       const int *this_bank, int n_this, const int *other_bank, int n_other,
                       const int *a_this, const int *a_other,
                       const int *cand, int ncand, double beta, int dither,
                       int *new_bank)
{
    memcpy(new_bank, this_bank, sizeof(int) * (size_t)n_this);
    double *hagg = malloc((size_t)n_other * (size_t)gp * sizeof(*hagg));
    if (!hagg)
        return -1;
    int used_map[ZXN_MAX_GRID];
    int used_list[ZXN_MAX_GRID];
    for (int s = 0; s < n_this; s++) {
        int any = 0;
        for (int c = 0; c < ncell; c++)
            if (a_this[c] == s) { any = 1; break; }
        if (!any) continue;
        memset(used_map, -1, sizeof(used_map));
        int nused = 0;
        for (int c = 0; c < ncell; c++) {
            if (a_this[c] != s) continue;
            int u = a_other[c];
            if (u >= 0 && u < n_other && used_map[u] < 0) {
                used_map[u] = nused;
                used_list[nused++] = u;
            }
        }
        /* np.unique sorts used indices; do the same for determinism */
        for (int i = 1; i < nused; i++) {
            int cur = used_list[i], j = i;
            while (j > 0 && used_list[j - 1] > cur) {
                used_list[j] = used_list[j - 1];
                j--;
            }
            used_list[j] = cur;
        }
        for (int u = 0; u < nused; u++) used_map[used_list[u]] = u;
        memset(hagg, 0, sizeof(double) * (size_t)nused * (size_t)gp);
        for (int c = 0; c < ncell; c++) {
            if (a_this[c] != s) continue;
            if (a_other[c] < 0 || a_other[c] >= n_other) continue;
            int u = used_map[a_other[c]];
            double *row = hagg + (size_t)u * (size_t)gp;
            const double *hrow = hp + (size_t)c * (size_t)gp;
            for (int g = 0; g < gp; g++)
                row[g] += hrow[g];
        }
        int pc[ZXN_MAX_GRID];
        for (int u = 0; u < nused; u++)
            pc[u] = other_bank[used_list[u]];
        new_bank[s] = (int)best_color_for_aggregate(hagg, nused, gp, d, pc, cand, ncand, beta, dither);
    }
    free(hagg);
    return 0;
}

static int select_ulanext_banks_full(const zxn_image_t *img, int mode_8x1, uint8_t mask,
                                     int bits, zxn_metric_t metric, int dither, double beta,
                                     int iters, unsigned seed, zxn_rgb_t *ink_rgb,
                                     zxn_rgb_t *pap_rgb, double *cost_out)
{
    int n_ink, n_pap;
    zxn_ulanext_tier(mask, &n_ink, &n_pap);
    bank_hist_t bh;
    if (bank_hist_build(img, mode_8x1, bits, &bh) != 0)
        return -1;
    int ncell = bh.ncell, gp = bh.gp;
    int *present = bh.present;
    double *hp = bh.hp;
    zxn_rgb_t grid[ZXN_MAX_GRID];
    zxn_make_grid(bits, grid);

    double *space = malloc((size_t)gp * 3 * sizeof(double));
    double *d = malloc((size_t)gp * (size_t)gp * sizeof(double));
    double *weights = malloc((size_t)gp * sizeof(double));
    if (!space || !d || !weights) {
        bank_hist_free(&bh); free(space); free(d); free(weights); return -1;
    }
    for (int p = 0; p < gp; p++) {
        zxn_to_space(grid[present[p]], metric, space + (size_t)p * 3);
        double sum = 0.0;
        for (int c = 0; c < ncell; c++)
            sum += hp[(size_t)c * (size_t)gp + (size_t)p];
        weights[p] = sum;
    }
    for (int i = 0; i < gp; i++)
        for (int j = 0; j < gp; j++)
            d[(size_t)i * (size_t)gp + (size_t)j] =
                zxn_sq_dist_space(space + (size_t)i * 3, space + (size_t)j * 3);

    unsigned char *allowed_ink = malloc((size_t)(unsigned)gp);
    unsigned char *allowed_pap = malloc((size_t)(unsigned)gp);
    if (!allowed_ink || !allowed_pap) {
        free(space); free(d); free(weights); bank_hist_free(&bh);
        free(allowed_ink); free(allowed_pap); return -1;
    }
    for (int p = 0; p < gp; p++) { allowed_ink[p] = 1; allowed_pap[p] = 1; }
    if (mask == 0xFF && bits == 9) {
        int any = 0;
        for (int p = 0; p < gp; p++) {
            uint8_t b = grid[present[p]].b;
            int ok = (b == 0 || b == 109 || b == 182 || b == 255);
            allowed_pap[p] = (unsigned char)ok;
            if (ok) any = 1;
        }
        if (!any)
            for (int p = 0; p < gp; p++) allowed_pap[p] = 1;
    }
    int *cand_ink = malloc((size_t)gp * sizeof(int));
    int *cand_pap = malloc((size_t)gp * sizeof(int));
    int nci = 0, ncp = 0;
    for (int p = 0; p < gp; p++) {
        if (allowed_ink[p]) cand_ink[nci++] = p;
        if (allowed_pap[p]) cand_pap[ncp++] = p;
    }
    int fill_i = nci > 0 ? cand_ink[0] : 0;
    int fill_p = ncp > 0 ? cand_pap[0] : 0;

    int best_total_set = 0;
    double best_total = DBL_MAX;
    int best_ink[ZXN_MAX_GRID], best_pap[ZXN_MAX_GRID];
    double *s = malloc((size_t)gp * (size_t)n_ink * (size_t)n_pap * sizeof(double));
    int *ai = malloc((size_t)ncell * sizeof(int));
    int *ap = malloc((size_t)ncell * sizeof(int));
    double *best_pair = malloc((size_t)gp * sizeof(*best_pair));
    double *served = malloc((size_t)gp * sizeof(double));
    int *ink = malloc((size_t)ZXN_MAX_GRID * sizeof(int));
    int *pap = malloc((size_t)ZXN_MAX_GRID * sizeof(int));
    int *newink = malloc((size_t)ZXN_MAX_GRID * sizeof(int));
    int *newpap = malloc((size_t)ZXN_MAX_GRID * sizeof(int));
    if (!s || !ai || !ap || !best_pair || !served || !ink || !pap || !newink || !newpap) {
        free(space); free(d); free(weights); bank_hist_free(&bh); free(allowed_ink); free(allowed_pap);
        free(cand_ink); free(cand_pap); free(s); free(ai); free(ap); free(best_pair);
        free(served); free(ink); free(pap); free(newink); free(newpap);
        return -1;
    }
    zxn_rng_t rng;
    zxn_rng_seed(&rng, seed);
    int failed = 0;

    for (int init = 0; init < 2; init++) {
        int ni, np;
        if (init == 0) {
            ni = kmeans_idx(d, gp, weights, n_ink, &rng, allowed_ink, 30, NULL, 0, ink);
            np = kmeans_idx(d, gp, weights, n_pap, &rng, allowed_pap, 30, NULL, 0, pap);
        } else {
            double lum[ZXN_MAX_GRID];
            for (int p = 0; p < gp; p++)
                lum[p] = (metric == ZXN_METRIC_OKLAB) ? space[(size_t)p * 3] :
                          space[(size_t)p * 3] + space[(size_t)p * 3 + 1] + space[(size_t)p * 3 + 2];
            int order[ZXN_MAX_GRID];
            for (int p = 0; p < gp; p++) order[p] = p;
            for (int i = 1; i < gp; i++) {
                int cur = order[i], j = i;
                while (j > 0 && lum[order[j - 1]] > lum[cur]) {
                    order[j] = order[j - 1];
                    j--;
                }
                order[j] = cur;
            }
            double wsum = 0.0;
            for (int p = 0; p < gp; p++) wsum += weights[p];
            unsigned char dark[ZXN_MAX_GRID];
            memset(dark, 0, sizeof(dark));
            double acc = 0.0;
            for (int i = 0; i < gp; i++) {
                acc += weights[order[i]];
                if (wsum > 0.0 && acc / wsum <= 0.5)
                    dark[order[i]] = 1;
            }
            int ndark = 0;
            for (int p = 0; p < gp; p++) ndark += dark[p];
            if (ndark == 0 || ndark == gp) {
                /* median fallback: values <= lower-middle element */
                double sorted_lum[ZXN_MAX_GRID];
                for (int p = 0; p < gp; p++) sorted_lum[p] = lum[p];
                for (int i = 1; i < gp; i++) {
                    double cur = sorted_lum[i]; int j = i;
                    while (j > 0 && sorted_lum[j - 1] > cur) { sorted_lum[j] = sorted_lum[j - 1]; j--; }
                    sorted_lum[j] = cur;
                }
                double med = (gp % 2) ? sorted_lum[gp / 2] :
                             (sorted_lum[gp / 2 - 1] + sorted_lum[gp / 2]) * 0.5;
                for (int p = 0; p < gp; p++) dark[p] = lum[p] <= med;
            }
            unsigned char ai_allowed[ZXN_MAX_GRID], ap_allowed[ZXN_MAX_GRID];
            int any_light = 0, any_dark = 0;
            for (int p = 0; p < gp; p++) {
                ai_allowed[p] = (unsigned char)(allowed_ink[p] && !dark[p]);
                ap_allowed[p] = (unsigned char)(allowed_pap[p] && dark[p]);
                if (ai_allowed[p]) any_light = 1;
                if (ap_allowed[p]) any_dark = 1;
            }
            if (!any_light) memcpy(ai_allowed, allowed_ink, (size_t)gp);
            if (!any_dark) memcpy(ap_allowed, allowed_pap, (size_t)gp);
            ni = kmeans_idx(d, gp, weights, n_ink, &rng, ai_allowed, 30, NULL, 0, ink);
            np = kmeans_idx(d, gp, weights, n_pap, &rng, ap_allowed, 30, NULL, 0, pap);
        }
        fit_size(ink, ni, n_ink, fill_i);
        fit_size(pap, np, n_pap, fill_p);
        ni = n_ink;
        np = n_pap;
        double prev = DBL_MAX;
        double total = 0.0;
        for (int it = 0; it < iters; it++) {
            assign_pairs_cost(hp, ncell, gp, d, ink, ni, pap, np, beta, dither,
                              ai, ap, &total, s, best_pair);
            if (total >= prev * (1.0 - 1e-4))
                break;
            prev = total;
            for (int g = 0; g < gp; g++)
                served[g] = weights[g] * best_pair[g];
            reseed_empty(ink, ni, ai, ncell, served, gp, allowed_ink);
            reseed_empty(pap, np, ap, ncell, served, gp, allowed_pap);
            if (update_bank(hp, ncell, gp, d, ink, ni, pap, np, ai, ap,
                            cand_ink, nci, beta, dither, newink) != 0) {
                failed = 1;
                break;
            }
            memcpy(ink, newink, sizeof(int) * (size_t)ni);
            assign_pairs_cost(hp, ncell, gp, d, ink, ni, pap, np, beta, dither,
                              ai, ap, &total, s, best_pair);
            if (update_bank(hp, ncell, gp, d, pap, np, ink, ni, ap, ai,
                            cand_pap, ncp, beta, dither, newpap) != 0) {
                failed = 1;
                break;
            }
            memcpy(pap, newpap, sizeof(int) * (size_t)np);
        }
        if (failed)
            break;
        assign_pairs_cost(hp, ncell, gp, d, ink, ni, pap, np, beta, dither,
                          ai, ap, &total, s, best_pair);
        if (!best_total_set || total < best_total) {
            best_total_set = 1;
            best_total = total;
            memcpy(best_ink, ink, sizeof(int) * (size_t)ni);
            memcpy(best_pap, pap, sizeof(int) * (size_t)np);
        }
    }

    if (!failed) {
        for (int i = 0; i < n_ink; i++) ink_rgb[i] = grid[present[best_ink[i]]];
        for (int i = 0; i < n_pap; i++) pap_rgb[i] = grid[present[best_pap[i]]];
        if (cost_out) *cost_out = best_total;
    }
    free(space); free(d); free(weights); bank_hist_free(&bh); free(allowed_ink); free(allowed_pap);
    free(cand_ink); free(cand_pap); free(s); free(ai); free(ap); free(best_pair);
    free(served); free(ink); free(pap); free(newink); free(newpap);
    return failed ? -1 : 0;
}

/* Cell-pair space solver. */
static void compute_cell_pairs(const double *hp, int ncell, int gp, const double *d,
                               double beta, int dither, int max_cand,
                               int *a_out, int *b_out, double *wa_out, double *wb_out)
{
    for (int c = 0; c < ncell; c++) {
        const double *hrow = hp + (size_t)c * (size_t)gp;
        int nz[ZXN_MAX_GRID], nnz = 0;
        double cnt[ZXN_MAX_GRID];
        for (int g = 0; g < gp; g++) {
            if (hrow[g] > 0.0) {
                nz[nnz] = g;
                cnt[nnz] = hrow[g];
                nnz++;
            }
        }
        if (nnz == 1) {
            a_out[c] = b_out[c] = nz[0];
            wa_out[c] = cnt[0];
            wb_out[c] = 0.0;
            continue;
        }
        /* Pick the max_cand most frequent colours, then try all pairs. */
        int cand[ZXN_MAX_GRID];
        for (int i = 0; i < nnz; i++) cand[i] = i;
        for (int i = 1; i < nnz; i++) {
            int cur = cand[i], j = i;
            while (j > 0 && cnt[cand[j - 1]] < cnt[cur]) {
                cand[j] = cand[j - 1];
                j--;
            }
            cand[j] = cur;
        }
        int ncand = max_cand < 1 ? 1 : (nnz < max_cand ? nnz : max_cand);
        int best_i = 0, best_j = 1;
        double best_cost = DBL_MAX;
        for (int i = 0; i < ncand; i++) {
            for (int j = i + 1; j < ncand; j++) {
                int ia = cand[i], ib = cand[j];
                int ca = nz[ia], cb = nz[ib];
                double ab = d[(size_t)ca * (size_t)gp + (size_t)cb];
                double cost = 0.0;
                for (int k = 0; k < nnz; k++) {
                    int g = nz[k];
                    double pa = d[(size_t)g * (size_t)gp + (size_t)ca];
                    double pb = d[(size_t)g * (size_t)gp + (size_t)cb];
                    cost += cnt[k] * mix_cost(pa, pb, ab, beta, dither);
                }
                if (cost < best_cost) {
                    best_cost = cost;
                    best_i = ia;
                    best_j = ib;
                }
            }
        }
        int ca = nz[best_i], cb = nz[best_j];
        a_out[c] = ca;
        b_out[c] = cb;
        double ab = d[(size_t)ca * (size_t)gp + (size_t)cb];
        double wa = 0.0, wb = 0.0;
        for (int k = 0; k < nnz; k++) {
            int g = nz[k];
            double pa = d[(size_t)g * (size_t)gp + (size_t)ca];
            double pb = d[(size_t)g * (size_t)gp + (size_t)cb];
            double t;
            if (dither) {
                t = (ab > 0.0) ? ((pa + ab - pb) * 0.5 / ab) : 0.0;
                if (t < 0.0) t = 0.0;
                else if (t > 1.0) t = 1.0;
            } else {
                t = (pb < pa) ? 1.0 : 0.0;
            }
            wa += cnt[k] * (1.0 - t);
            wb += cnt[k] * t;
        }
        wa_out[c] = wa;
        wb_out[c] = wb;
    }
}

static int select_ulanext_banks_pairs(const zxn_image_t *img, int mode_8x1, uint8_t mask,
                                      int bits, zxn_metric_t metric, int dither, double beta,
                                      unsigned seed, double weight_power, double min_share,
                                      zxn_rgb_t *ink_rgb, zxn_rgb_t *pap_rgb, double *cost_out)
{
    int n_ink, n_pap;
    zxn_ulanext_tier(mask, &n_ink, &n_pap);
    bank_hist_t bh;
    if (bank_hist_build(img, mode_8x1, bits, &bh) != 0)
        return -1;
    int gp = bh.gp, ncell = bh.ncell;
    int *present = bh.present;
    double *hp = bh.hp;
    zxn_rgb_t grid[ZXN_MAX_GRID];
    zxn_make_grid(bits, grid);
    double *space = malloc((size_t)gp * 3 * sizeof(double));
    double *d = malloc((size_t)gp * (size_t)gp * sizeof(double));
    double *lum = malloc((size_t)gp * sizeof(double));
    unsigned char *allowed_ink = malloc((size_t)(unsigned)gp);
    unsigned char *allowed_pap = malloc((size_t)(unsigned)gp);
    int *a = malloc((size_t)ncell * sizeof(int));
    int *b = malloc((size_t)ncell * sizeof(int));
    double *wa = malloc((size_t)ncell * sizeof(double));
    double *wb = malloc((size_t)ncell * sizeof(double));
    double *w_ink = malloc((size_t)gp * sizeof(double));
    double *w_pap = malloc((size_t)gp * sizeof(double));
    double *mi = malloc((size_t)gp * sizeof(double));
    double *mp = malloc((size_t)gp * sizeof(double));
    double *c0 = malloc((size_t)ncell * sizeof(double));
    double *c1 = malloc((size_t)ncell * sizeof(double));
    unsigned char *flip = malloc((size_t)ncell);
    unsigned char *new_flip = malloc((size_t)ncell);
    int *ink = malloc((size_t)ZXN_MAX_GRID * sizeof(int));
    int *pap = malloc((size_t)ZXN_MAX_GRID * sizeof(int));
    if (!space || !d || !lum || !allowed_ink || !allowed_pap || !a || !b || !wa || !wb ||
        !w_ink || !w_pap || !mi || !mp || !c0 || !c1 || !flip || !new_flip || !ink || !pap) {
        bank_hist_free(&bh); free(space); free(d); free(lum); free(allowed_ink); free(allowed_pap);
        free(a); free(b); free(wa); free(wb); free(w_ink); free(w_pap); free(mi); free(mp);
        free(c0); free(c1); free(flip); free(new_flip); free(ink); free(pap);
        return -1;
    }
    for (int p = 0; p < gp; p++) {
        zxn_to_space(grid[present[p]], metric, space + (size_t)p * 3);
        lum[p] = (metric == ZXN_METRIC_OKLAB) ? space[(size_t)p * 3] :
                 space[(size_t)p * 3] + space[(size_t)p * 3 + 1] + space[(size_t)p * 3 + 2];
        allowed_ink[p] = 1;
        allowed_pap[p] = 1;
    }
    for (int i = 0; i < gp; i++)
        for (int j = 0; j < gp; j++)
            d[(size_t)i * (size_t)gp + (size_t)j] =
                zxn_sq_dist_space(space + (size_t)i * 3, space + (size_t)j * 3);
    if (mask == 0xFF && bits == 9) {
        int any = 0;
        for (int p = 0; p < gp; p++) {
            uint8_t bl = grid[present[p]].b;
            int ok = (bl == 0 || bl == 109 || bl == 182 || bl == 255);
            allowed_pap[p] = (unsigned char)ok;
            if (ok) any = 1;
        }
        if (!any)
            for (int p = 0; p < gp; p++) allowed_pap[p] = 1;
    }
    int fill_i = 0, fill_p = 0;
    for (int p = 0; p < gp; p++) {
        if (allowed_ink[p]) { fill_i = p; break; }
    }
    for (int p = 0; p < gp; p++) {
        if (allowed_pap[p]) { fill_p = p; break; }
    }
    compute_cell_pairs(hp, ncell, gp, d, beta, dither, 16, a, b, wa, wb);
    if (min_share > 0.0) {
        for (int c = 0; c < ncell; c++) {
            if (a[c] != b[c]) {
                double tot = wa[c] + wb[c];
                double mn = min_share * tot;
                if (wa[c] < mn) wa[c] = mn;
                if (wb[c] < mn) wb[c] = mn;
            }
        }
    }
    zxn_rng_t rng;
    zxn_rng_seed(&rng, seed);
    int have_best = 0;
    double best_total = DBL_MAX;
    int best_ink[ZXN_MAX_GRID], best_pap[ZXN_MAX_GRID];
    for (int init = 0; init < 3; init++) {
        for (int c = 0; c < ncell; c++) {
            if (init == 0) flip[c] = (unsigned char)(lum[a[c]] < lum[b[c]]);
            else if (init == 1) flip[c] = (unsigned char)(lum[a[c]] >= lum[b[c]]);
            else flip[c] = (unsigned char)(zxn_rng_double(&rng) < 0.5);
        }
        double total = 0.0;
        int ink_len = 0, pap_len = 0;
        for (int it = 0; it < 15; it++) {
            for (int p = 0; p < gp; p++) { w_ink[p] = 0.0; w_pap[p] = 0.0; }
            for (int c = 0; c < ncell; c++) {
                int ei, ep;
                double wi, wq;
                if (flip[c]) { ei = b[c]; wi = wb[c]; ep = a[c]; wq = wa[c]; }
                else { ei = a[c]; wi = wa[c]; ep = b[c]; wq = wb[c]; }
                w_ink[ei] += wi;
                w_pap[ep] += wq;
            }
            for (int p = 0; p < gp; p++) {
                w_ink[p] = pow(w_ink[p], weight_power);
                w_pap[p] = pow(w_pap[p], weight_power);
            }
            ink_len = kmeans_idx(d, gp, w_ink, n_ink, &rng, allowed_ink, 30,
                                 ink_len > 0 ? ink : NULL, ink_len, ink);
            fit_size(ink, ink_len, n_ink, fill_i);
            ink_len = n_ink;
            pap_len = kmeans_idx(d, gp, w_pap, n_pap, &rng, allowed_pap, 30,
                                 pap_len > 0 ? pap : NULL, pap_len, pap);
            fit_size(pap, pap_len, n_pap, fill_p);
            pap_len = n_pap;
            for (int p = 0; p < gp; p++) {
                double mn_i = DBL_MAX, mn_p = DBL_MAX;
                for (int k = 0; k < ink_len; k++) {
                    double dd = d[(size_t)p * (size_t)gp + (size_t)ink[k]];
                    if (dd < mn_i) mn_i = dd;
                }
                for (int k = 0; k < pap_len; k++) {
                    double dd = d[(size_t)p * (size_t)gp + (size_t)pap[k]];
                    if (dd < mn_p) mn_p = dd;
                }
                mi[p] = mn_i;
                mp[p] = mn_p;
            }
            total = 0.0;
            int same = 1;
            for (int c = 0; c < ncell; c++) {
                c0[c] = wa[c] * mi[a[c]] + wb[c] * mp[b[c]];
                c1[c] = wa[c] * mp[a[c]] + wb[c] * mi[b[c]];
                new_flip[c] = (unsigned char)(c1[c] < c0[c]);
                total += c0[c] < c1[c] ? c0[c] : c1[c];
                if (new_flip[c] != flip[c]) same = 0;
            }
            if (same)
                break;
            memcpy(flip, new_flip, (size_t)ncell);
        }
        if (!have_best || total < best_total) {
            have_best = 1;
            best_total = total;
            memcpy(best_ink, ink, sizeof(int) * (size_t)n_ink);
            memcpy(best_pap, pap, sizeof(int) * (size_t)n_pap);
        }
    }
    for (int i = 0; i < n_ink; i++) ink_rgb[i] = grid[present[best_ink[i]]];
    for (int i = 0; i < n_pap; i++) pap_rgb[i] = grid[present[best_pap[i]]];
    if (cost_out) *cost_out = best_total;
    bank_hist_free(&bh); free(space); free(d); free(lum); free(allowed_ink); free(allowed_pap);
    free(a); free(b); free(wa); free(wb); free(w_ink); free(w_pap); free(mi); free(mp);
    free(c0); free(c1); free(flip); free(new_flip); free(ink); free(pap);
    return 0;
}

static int select_ff_banks(const zxn_image_t *img, int mode_8x1, int bits,
                           zxn_metric_t metric, int dither, double beta,
                           int shortlist, int exhaustive, unsigned seed,
                           zxn_rgb_t *ink_rgb, zxn_rgb_t *pap_rgb, double *cost_out)
{
    bank_hist_t bh;
    if (bank_hist_build(img, mode_8x1, bits, &bh) != 0)
        return -1;
    int gsize = bh.gsize, ncell = bh.ncell, gp = bh.gp;
    int *present = bh.present;
    double *hp = bh.hp;
    zxn_rgb_t grid[ZXN_MAX_GRID];
    zxn_make_grid(bits, grid);
    double *space_p = malloc((size_t)gp * 3 * sizeof(double));
    double *d = malloc((size_t)gp * (size_t)gp * sizeof(double));
    if (!space_p || !d) { bank_hist_free(&bh); free(space_p); free(d); return -1; }
    for (int p = 0; p < gp; p++)
        zxn_to_space(grid[present[p]], metric, space_p + (size_t)p * 3);
    for (int i = 0; i < gp; i++)
        for (int j = 0; j < gp; j++)
            d[(size_t)i * (size_t)gp + (size_t)j] =
                zxn_sq_dist_space(space_p + (size_t)i * 3, space_p + (size_t)j * 3);

    int pap_idx[ZXN_MAX_GRID], npap = 0;
    int ink_idx[ZXN_MAX_GRID], nink = 0;
    if (bits == 8) {
        for (int i = 0; i < gsize; i++) { pap_idx[npap++] = i; ink_idx[nink++] = i; }
    } else {
        for (int i = 0; i < gsize; i++) {
            uint8_t bl = grid[i].b;
            if (bl == 0 || bl == 109 || bl == 182 || bl == 255)
                pap_idx[npap++] = i;
        }
        for (int p = 0; p < gp; p++)
            ink_idx[nink++] = present[p];
    }
    double *sp_pap = malloc((size_t)npap * 3 * sizeof(double));
    double *sp_ink = malloc((size_t)nink * 3 * sizeof(double));
    double *d_gp = malloc((size_t)gp * (size_t)npap * sizeof(double));
    double *d_gc = malloc((size_t)gp * (size_t)nink * sizeof(double));
    double *d_cp = malloc((size_t)nink * (size_t)npap * sizeof(double));
    int *a = malloc((size_t)ncell * sizeof(int));
    int *b = malloc((size_t)ncell * sizeof(int));
    double *wa = malloc((size_t)ncell * sizeof(double));
    double *wb = malloc((size_t)ncell * sizeof(double));
    double *cost_a = malloc((size_t)npap * sizeof(double));
    int *order = malloc((size_t)npap * sizeof(int));
    if (!sp_pap || !sp_ink || !d_gp || !d_gc || !d_cp || !a || !b || !wa || !wb ||
        !cost_a || !order) {
        bank_hist_free(&bh); free(space_p); free(d); free(sp_pap); free(sp_ink);
        free(d_gp); free(d_gc); free(d_cp); free(a); free(b); free(wa); free(wb);
        free(cost_a); free(order);
        return -1;
    }
    for (int i = 0; i < npap; i++)
        zxn_to_space(grid[pap_idx[i]], metric, sp_pap + (size_t)i * 3);
    for (int i = 0; i < nink; i++)
        zxn_to_space(grid[ink_idx[i]], metric, sp_ink + (size_t)i * 3);
    for (int g = 0; g < gp; g++) {
        for (int p = 0; p < npap; p++)
            d_gp[(size_t)g * (size_t)npap + (size_t)p] =
                zxn_sq_dist_space(space_p + (size_t)g * 3, sp_pap + (size_t)p * 3);
        for (int c = 0; c < nink; c++)
            d_gc[(size_t)g * (size_t)nink + (size_t)c] =
                zxn_sq_dist_space(space_p + (size_t)g * 3, sp_ink + (size_t)c * 3);
    }
    for (int c = 0; c < nink; c++)
        for (int p = 0; p < npap; p++)
            d_cp[(size_t)c * (size_t)npap + (size_t)p] =
                zxn_sq_dist_space(sp_ink + (size_t)c * 3, sp_pap + (size_t)p * 3);

    compute_cell_pairs(hp, ncell, gp, d, beta, dither, 16, a, b, wa, wb);
    for (int p = 0; p < npap; p++) {
        double sum = 0.0;
        for (int c = 0; c < ncell; c++) {
            double v0 = wb[c] * d_gp[(size_t)b[c] * (size_t)npap + (size_t)p];
            double v1 = wa[c] * d_gp[(size_t)a[c] * (size_t)npap + (size_t)p];
            sum += v0 < v1 ? v0 : v1;
        }
        cost_a[p] = sum;
        order[p] = p;
    }
    for (int i = 1; i < npap; i++) {
        int cur = order[i], j = i;
        while (j > 0 && cost_a[order[j - 1]] > cost_a[cur]) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = cur;
    }
    int ntodo = exhaustive ? npap : (shortlist < npap ? shortlist : npap);
    if (ntodo < 1) ntodo = 1;
    int p_star = order[0];
    double best_cost = DBL_MAX;
    double *S = malloc((size_t)nink * (size_t)gp * sizeof(*S));
    if (!S) {
        bank_hist_free(&bh); free(space_p); free(d); free(sp_pap); free(sp_ink); free(d_gp); free(d_gc);
        free(d_cp); free(a); free(b); free(wa); free(wb); free(cost_a); free(order);
        return -1;
    }
    for (int ti = 0; ti < ntodo; ti++) {
        int p = order[ti];
        for (int ci = 0; ci < nink; ci++) {
            double ab = d_cp[(size_t)ci * (size_t)npap + (size_t)p];
            double *srow = S + (size_t)ci * (size_t)gp;
            for (int g = 0; g < gp; g++) {
                double pa = d_gc[(size_t)g * (size_t)nink + (size_t)ci];
                double pb = d_gp[(size_t)g * (size_t)npap + (size_t)p];
                srow[g] = mix_cost(pa, pb, ab, beta, dither);
            }
        }
        double total = 0.0;
        for (int c = 0; c < ncell; c++) {
            const double *hrow = hp + (size_t)c * (size_t)gp;
            double best = DBL_MAX;
            for (int ci = 0; ci < nink; ci++) {
                const double *srow = S + (size_t)ci * (size_t)gp;
                double cost = 0.0;
                for (int g = 0; g < gp; g++) {
                    double cnt = hrow[g];
                    if (cnt == 0.0) continue;
                    cost += cnt * srow[g];
                }
                if (cost < best) best = cost;
            }
            total += best;
        }
        if (total < best_cost) {
            best_cost = total;
            p_star = p;
        }
    }
    if (bits == 8) {
        for (int i = 0; i < 256; i++) ink_rgb[i] = grid[i];
        pap_rgb[0] = grid[pap_idx[p_star]];
    } else {
        /* choose 256 inks via k-means over best ink per cell for p_star */
        double *w = calloc((size_t)nink, sizeof(double));
        if (!w) {
            free(S);
            bank_hist_free(&bh); free(space_p); free(d); free(sp_pap); free(sp_ink); free(d_gp);
            free(d_gc); free(d_cp); free(a); free(b); free(wa); free(wb); free(cost_a); free(order);
            return -1;
        }
        for (int ci = 0; ci < nink; ci++) {
            double ab = d_cp[(size_t)ci * (size_t)npap + (size_t)p_star];
            double *srow = S + (size_t)ci * (size_t)gp;
            for (int g = 0; g < gp; g++) {
                double pa = d_gc[(size_t)g * (size_t)nink + (size_t)ci];
                double pb = d_gp[(size_t)g * (size_t)npap + (size_t)p_star];
                srow[g] = mix_cost(pa, pb, ab, beta, dither);
            }
        }
        for (int c = 0; c < ncell; c++) {
            const double *hrow = hp + (size_t)c * (size_t)gp;
            double best = DBL_MAX;
            int bestc = 0;
            for (int ci = 0; ci < nink; ci++) {
                const double *srow = S + (size_t)ci * (size_t)gp;
                double cost = 0.0;
                for (int g = 0; g < gp; g++) {
                    double cnt = hrow[g];
                    if (cnt == 0.0) continue;
                    cost += cnt * srow[g];
                }
                if (cost < best) { best = cost; bestc = ci; }
            }
            w[bestc] += 1.0;
        }
        zxn_rng_t rng;
        zxn_rng_seed(&rng, seed);
        unsigned char *allowed = malloc((size_t)gp);
        int *centers = malloc((size_t)ZXN_MAX_GRID * sizeof(int));
        if (!allowed || !centers) {
            free(w); free(allowed); free(centers); free(S);
            bank_hist_free(&bh); free(space_p); free(d); free(sp_pap); free(sp_ink); free(d_gp);
            free(d_gc); free(d_cp); free(a); free(b); free(wa); free(wb); free(cost_a); free(order);
            return -1;
        }
        for (int i = 0; i < gp; i++) allowed[i] = 1;
        int nc = kmeans_idx(d, gp, w, 256, &rng, allowed, 30, NULL, 0, centers);
        fit_size(centers, nc, 256, nc > 0 ? centers[0] : 0);
        for (int i = 0; i < 256; i++)
            ink_rgb[i] = grid[ink_idx[centers[i]]];
        pap_rgb[0] = grid[pap_idx[p_star]];
        free(w); free(allowed); free(centers);
    }
    if (cost_out) *cost_out = best_cost;
    free(S);
    bank_hist_free(&bh); free(space_p); free(d); free(sp_pap); free(sp_ink); free(d_gp); free(d_gc);
    free(d_cp); free(a); free(b); free(wa); free(wb); free(cost_a); free(order);
    return 0;
}

/* Legacy banks from unconstrained pairs. */
static void legacy_extend_unique(zxn_rgb_t *target, int *tn, int limit,
                                 const zxn_rgb_t *cand, int ncand)
{
    for (int i = 0; i < ncand && *tn < limit; i++) {
        zxn_rgb_t q = zxn_quantize_9bit(cand[i]);
        int dup = 0;
        for (int j = 0; j < *tn; j++)
            if (target[j].r == q.r && target[j].g == q.g && target[j].b == q.b) { dup = 1; break; }
        if (!dup) target[(*tn)++] = q;
    }
}

static int legacy_banks(const zxn_image_t *helper, const zxn_pair_t *pairs, int npairs,
                        uint8_t mask, zxn_rgb_t *ink_bank, int *ink_n_out,
                        zxn_rgb_t *paper_bank, int *paper_n_out)
{
    int n_ink, n_pap;
    zxn_ulanext_tier(mask, &n_ink, &n_pap);
    /* pixel frequency in first-appearance order */
    zxn_rgb_t px_colors[512];
    double px_counts[512];
    int npx_colors = 0;
    size_t npx = (size_t)helper->w * (size_t)helper->h;
    for (size_t i = 0; i < npx; i++) {
        zxn_rgb_t c = zxn_quantize_9bit(helper->px[i]);
        int found = -1;
        for (int k = 0; k < npx_colors; k++)
            if (px_colors[k].r == c.r && px_colors[k].g == c.g && px_colors[k].b == c.b) { found = k; break; }
        if (found < 0) {
            px_colors[npx_colors] = c;
            px_counts[npx_colors] = 1.0;
            npx_colors++;
        } else {
            px_counts[found] += 1.0;
        }
    }
    zxn_rgb_t paper_keys[512], ink_keys[512];
    double paper_scores[512], ink_scores[512];
    int npk = 0, nik = 0;
    for (int i = 0; i < npairs; i++) {
        zxn_rgb_t pc = pairs[i].paper, ic = pairs[i].ink;
        int found = -1;
        for (int k = 0; k < npk; k++)
            if (paper_keys[k].r == pc.r && paper_keys[k].g == pc.g && paper_keys[k].b == pc.b) { found = k; break; }
        if (found < 0) { paper_keys[npk] = pc; paper_scores[npk] = 0; found = npk++; }
        paper_scores[found] += (double)pairs[i].weight;
        found = -1;
        for (int k = 0; k < nik; k++)
            if (ink_keys[k].r == ic.r && ink_keys[k].g == ic.g && ink_keys[k].b == ic.b) { found = k; break; }
        if (found < 0) { ink_keys[nik] = ic; ink_scores[nik] = 0; found = nik++; }
        ink_scores[found] += (double)pairs[i].weight;
    }
    int porder[512], iorder[512], aorder[512];
    for (int i = 0; i < npk; i++) porder[i] = i;
    for (int i = 1; i < npk; i++) {
        int cur = porder[i], j = i;
        while (j > 0 && paper_scores[porder[j - 1]] < paper_scores[cur]) { porder[j] = porder[j - 1]; j--; }
        porder[j] = cur;
    }
    for (int i = 0; i < nik; i++) iorder[i] = i;
    for (int i = 1; i < nik; i++) {
        int cur = iorder[i], j = i;
        while (j > 0 && ink_scores[iorder[j - 1]] < ink_scores[cur]) { iorder[j] = iorder[j - 1]; j--; }
        iorder[j] = cur;
    }
    for (int i = 0; i < npx_colors; i++) aorder[i] = i;
    for (int i = 1; i < npx_colors; i++) {
        int cur = aorder[i], j = i;
        while (j > 0 && px_counts[aorder[j - 1]] < px_counts[cur]) { aorder[j] = aorder[j - 1]; j--; }
        aorder[j] = cur;
    }
    zxn_rgb_t ranked_papers[512], ranked_inks[512], ranked_all[512];
    for (int i = 0; i < npk; i++) ranked_papers[i] = paper_keys[porder[i]];
    for (int i = 0; i < nik; i++) ranked_inks[i] = ink_keys[iorder[i]];
    for (int i = 0; i < npx_colors; i++) ranked_all[i] = px_colors[aorder[i]];

    if (mask == 0xFF) {
        int in = 0;
        int limit = 256;
        legacy_extend_unique(ink_bank, &in, limit, ranked_inks, nik);
        legacy_extend_unique(ink_bank, &in, limit, ranked_all, npx_colors);
        zxn_rgb_t black = {0, 0, 0};
        legacy_extend_unique(ink_bank, &in, limit, &black, 1);
        while (in < limit) ink_bank[in++] = (zxn_rgb_t){0, 0, 0};
        zxn_rgb_t sp = npk > 0 ? ranked_papers[0] : (zxn_rgb_t){0, 0, 0};
        paper_bank[0] = zxn_quantize_8bit(sp);
        *ink_n_out = 256;
        *paper_n_out = 1;
        return 0;
    }
    zxn_rgb_t black = {0, 0, 0};
    int in = 0;
    legacy_extend_unique(ink_bank, &in, n_ink, ranked_inks, nik);
    legacy_extend_unique(ink_bank, &in, n_ink, ranked_all, npx_colors);
    legacy_extend_unique(ink_bank, &in, n_ink, &black, 1);
    while (in < n_ink) ink_bank[in++] = (zxn_rgb_t){0, 0, 0};
    int pn = 0;
    legacy_extend_unique(paper_bank, &pn, n_pap, ranked_papers, npk);
    legacy_extend_unique(paper_bank, &pn, n_pap, ranked_all, npx_colors);
    legacy_extend_unique(paper_bank, &pn, n_pap, &black, 1);
    while (pn < n_pap) paper_bank[pn++] = (zxn_rgb_t){0, 0, 0};
    *ink_n_out = n_ink;
    *paper_n_out = n_pap;
    return 0;
}

/* Assign attributes using the matched bank cost. */
static int assign_attributes_impl(const zxn_image_t *img, int mode_8x1, uint8_t mask,
                                  const zxn_rgb_t *ink_bank, int n_ink,
                                  const zxn_rgb_t *paper_bank, int n_pap,
                                  int bits, zxn_metric_t metric, double beta, int dither,
                                  uint8_t *attrs_out)
{
    bank_hist_t bh;
    if (bank_hist_build(img, mode_8x1, bits, &bh) != 0)
        return -1;
    int gp = bh.gp, ncell = bh.ncell;
    int *present = bh.present;
    double *hp = bh.hp;
    zxn_rgb_t grid[ZXN_MAX_GRID];
    zxn_make_grid(bits, grid);
    double *sp = malloc((size_t)gp * 3 * sizeof(double));
    double *ink_sp = malloc((size_t)n_ink * 3 * sizeof(double));
    double *pap_sp = malloc((size_t)n_pap * 3 * sizeof(double));
    double *pa = malloc((size_t)gp * (size_t)n_ink * sizeof(double));
    double *pb = malloc((size_t)gp * (size_t)n_pap * sizeof(double));
    double *ab = malloc((size_t)n_ink * (size_t)n_pap * sizeof(double));
    if (!sp || !ink_sp || !pap_sp || !pa || !pb || !ab) {
        bank_hist_free(&bh); free(sp); free(ink_sp); free(pap_sp); free(pa); free(pb); free(ab);
        return -1;
    }
    for (int g = 0; g < gp; g++) zxn_to_space(grid[present[g]], metric, sp + (size_t)g * 3);
    for (int i = 0; i < n_ink; i++) zxn_to_space(ink_bank[i], metric, ink_sp + (size_t)i * 3);
    for (int i = 0; i < n_pap; i++) zxn_to_space(paper_bank[i], metric, pap_sp + (size_t)i * 3);
    for (int g = 0; g < gp; g++) {
        for (int i = 0; i < n_ink; i++)
            pa[(size_t)g * (size_t)n_ink + (size_t)i] =
                zxn_sq_dist_space(sp + (size_t)g * 3, ink_sp + (size_t)i * 3);
        for (int p = 0; p < n_pap; p++)
            pb[(size_t)g * (size_t)n_pap + (size_t)p] =
                zxn_sq_dist_space(sp + (size_t)g * 3, pap_sp + (size_t)p * 3);
    }
    for (int i = 0; i < n_ink; i++)
        for (int p = 0; p < n_pap; p++)
            ab[(size_t)i * (size_t)n_pap + (size_t)p] =
                zxn_sq_dist_space(ink_sp + (size_t)i * 3, pap_sp + (size_t)p * 3);
    for (int c = 0; c < ncell; c++) {
        const double *hrow = hp + (size_t)c * (size_t)gp;
        int best_i = 0, best_p = 0;
        double best = DBL_MAX;
        for (int i = 0; i < n_ink; i++) {
            for (int p = 0; p < n_pap; p++) {
                double cost = 0.0;
                double abv = ab[(size_t)i * (size_t)n_pap + (size_t)p];
                for (int g = 0; g < gp; g++) {
                    double cnt = hrow[g];
                    if (cnt == 0.0) continue;
                    double pav = pa[(size_t)g * (size_t)n_ink + (size_t)i];
                    double pbv = pb[(size_t)g * (size_t)n_pap + (size_t)p];
                    cost += cnt * mix_cost(pav, pbv, abv, beta, dither);
                }
                if (cost < best) {
                    best = cost;
                    best_i = i;
                    best_p = p;
                }
            }
        }
        int attr;
        if (mask == 0xFF) {
            attr = best_i;
        } else {
            int shift = 0;
            int m = n_ink;
            if (n_ink > 1) {
                while (m > 1) { shift++; m >>= 1; }
            }
            attr = best_i | (best_p << shift);
        }
        attrs_out[c] = (uint8_t)(attr & 0xFF);
    }
    bank_hist_free(&bh); free(sp); free(ink_sp); free(pap_sp); free(pa); free(pb); free(ab);
    return 0;
}

static int build_helper_9bit(const zxn_image_t *img, zxn_image_t *out)
{
    *out = zxn_image_alloc(img->w, img->h);
    if (!out->px) return -1;
    size_t n = (size_t)img->w * (size_t)img->h;
    for (size_t i = 0; i < n; i++)
        out->px[i] = zxn_quantize_9bit(img->px[i]);
    return 0;
}

int zxn_choose_banks_impl(const zxn_image_t *img, const zxn_palette_options_t *opt,
                          const char *method, zxn_palette_result_t *out)
{
    int n_ink, n_pap;
    if (img->w != 256 || img->h != 192)
        return -1;
    uint8_t mask = (uint8_t)opt->ulanext_mask;
    zxn_ulanext_tier(mask, &n_ink, &n_pap);
    int mode_8x1 = zxn_mode_8x1(opt->mode);
    const char *d = zxn_dither_canonical(opt->dither);
    int dither = strcmp(d, "none") != 0;
    zxn_rgb_t ink[ZXN_MAX_ULA_ENTRIES], pap[128];
    memset(ink, 0, sizeof(ink));
    memset(pap, 0, sizeof(pap));
    double cost = 0.0;
    int has_cost = 0;
    int rc = 0;

    if (strcmp(method, "legacy") == 0) {
        zxn_image_t helper;
        int ncell = mode_8x1 ? 192 * 32 : 24 * 32;
        zxn_pair_t *pairs = malloc((size_t)ncell * sizeof(*pairs));
        if (!pairs) return -1;
        if (build_helper_9bit(img, &helper) != 0) { free(pairs); return -1; }
        if (zxn_find_unconstrained_best_pairs(&helper, mode_8x1, pairs) != 0) {
            zxn_image_free(&helper); free(pairs); return -1;
        }
        legacy_banks(&helper, pairs, ncell, mask, ink, &n_ink, pap, &n_pap);
        zxn_image_free(&helper);
        free(pairs);
        if (opt->bits == 8) {
            for (int i = 0; i < n_ink; i++) ink[i] = zxn_quantize_8bit(ink[i]);
            for (int i = 0; i < n_pap; i++) pap[i] = zxn_quantize_8bit(pap[i]);
        }
    } else if (strcmp(method, "pair") == 0) {
        rc = select_ulanext_banks_pairs(img, mode_8x1, mask, opt->bits, opt->metric, dither,
                                        opt->beta, opt->seed, opt->bank_weight_power,
                                        opt->bank_min_share, ink, pap, &cost);
        has_cost = 1;
    } else if (strcmp(method, "pixel") == 0) {
        rc = select_ulanext_banks_full(img, mode_8x1, mask, opt->bits, opt->metric, dither,
                                       opt->beta, opt->pixel_iters, opt->seed, ink, pap, &cost);
        has_cost = 1;
    } else if (strcmp(method, "independent") == 0) {
        rc = select_ulanext_banks_full(img, mode_8x1, mask, opt->bits, opt->metric, dither,
                                       opt->beta, 0, opt->seed, ink, pap, &cost);
        has_cost = 1;
    } else if (strcmp(method, "paper") == 0) {
        rc = select_ff_banks(img, mode_8x1, opt->bits, opt->metric, dither, opt->beta,
                             opt->paper_shortlist, opt->exhaustive_paper, opt->seed,
                             ink, pap, &cost);
        has_cost = 1;
    } else {
        return -1;
    }
    if (rc != 0)
        return rc;

    out->ink_n = n_ink;
    out->paper_n = n_pap;
    memcpy(out->ink_bank, ink, sizeof(zxn_rgb_t) * (size_t)n_ink);
    memcpy(out->paper_bank, pap, sizeof(zxn_rgb_t) * (size_t)n_pap);
    if (has_cost) {
        out->cost = cost;
        out->has_cost = 1;
    }
    if (opt->assign) {
        int rows = mode_8x1 ? 192 : 24;
        out->attributes = malloc((size_t)rows * 32);
        if (!out->attributes)
            return -1;
        out->attr_rows = rows;
        out->attr_cols = 32;
        if (assign_attributes_impl(img, mode_8x1, mask, ink, n_ink, pap, n_pap,
                                   opt->bits, opt->metric, opt->beta, dither,
                                   out->attributes) != 0) {
            free(out->attributes);
            out->attributes = NULL;
            return -1;
        }
    }
    return 0;
}

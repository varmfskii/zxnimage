#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int select_ulanext_banks_full(const zxn_image_t *img, int mode_8x1, uint8_t mask,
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

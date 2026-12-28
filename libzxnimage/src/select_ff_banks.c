#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int select_ff_banks(const zxn_image_t *img, int mode_8x1, int bits,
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

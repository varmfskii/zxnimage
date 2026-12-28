#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int assign_attributes_impl(const zxn_image_t *img, int mode_8x1, uint8_t mask,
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

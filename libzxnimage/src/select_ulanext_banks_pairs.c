#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int select_ulanext_banks_pairs(const zxn_image_t *img, int mode_8x1, uint8_t mask,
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

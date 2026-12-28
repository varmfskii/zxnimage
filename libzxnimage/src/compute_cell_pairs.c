#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void compute_cell_pairs(const double *hp, int ncell, int gp, const double *d,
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

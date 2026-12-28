#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void assign_pairs_cost(const double *hp, int ncell, int gp, const double *d,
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

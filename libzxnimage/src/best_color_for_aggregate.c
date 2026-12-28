#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

double best_color_for_aggregate(const double *hagg, int nused, int gp,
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

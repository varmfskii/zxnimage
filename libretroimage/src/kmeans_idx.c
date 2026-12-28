#include "retro_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int kmeans_idx(const double *d, int gp, const double *w, int k,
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

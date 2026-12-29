#include "retro_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int build_kmeans_palette(const rgb_t *img, int size, int bits,
                             retro_metric_t metric, double weight_power,
                             unsigned seed, rgba_t *out, int *out_n)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "build_kmeans_palette(img=%p, size=%d, bits=%d, metric=%d, weight_power=%g, seed=%u, out=%p, out_n=%p)\n",
                (const void *)img,
                size,
                bits,
                (int)metric,
                weight_power,
                seed,
                (const void *)out,
                (const void *)out_n);
    rgba_t grid[ZXN_MAX_GRID];
    double w[ZXN_MAX_GRID];
    int present[ZXN_MAX_GRID], P = 0;
    double *d = NULL;
    double *wp = NULL;
    int k, g = zxn_grid_size(bits);
    int centers[ZXN_MAX_GRID], best_centers[ZXN_MAX_GRID];
    int best_n = 0;
    double best_cost = DBL_MAX;
    if (!out || !out_n || !zxn_metric_valid(metric) || (bits != 8 && bits != 9) ||
        !isfinite(weight_power))
        return -1;
    if (size < 1 || size > RETRO_MAX_PALETTE_SIZE)
        return -1;
    zxn_make_grid(bits, grid);
    zxn_grid_histogram(img, bits, w);
    for (int i = 0; i < g; i++)
        if (w[i] > 0.0)
            present[P++] = i;
    if (P == 0) {
        *out_n = 0;
        return 0;
    }
    d = malloc((size_t)g * (size_t)g * sizeof(*d));
    wp = malloc((size_t)P * sizeof(*wp));
    if (!d || !wp) { free(d); free(wp); return -1; }
    if (zxn_distance_matrix(grid, g, metric, d) != 0) {
        free(d); free(wp);
        return -1;
    }
    for (int p = 0; p < P; p++)
        wp[p] = pow(w[present[p]], weight_power);
    k = size < P ? size : P;

    zxn_rng_t rng;
    zxn_rng_seed(&rng, seed);
    for (int restart = 0; restart < 6; restart++) {
        int nc = 0;
        double dmin[ZXN_MAX_GRID];
        /* kmeans++ seeding */
        {
            double prob[ZXN_MAX_GRID];
            double total = 0.0;
            for (int p = 0; p < P; p++) total += wp[p];
            if (total <= 0.0) {
                for (int p = 0; p < P; p++) prob[p] = 1.0 / (double)P;
            } else {
                for (int p = 0; p < P; p++) prob[p] = wp[p] / total;
            }
            int first = zxn_rng_weighted(&rng, prob, P);
            centers[nc++] = present[first];
            for (int p = 0; p < P; p++)
                dmin[p] = d[(size_t)present[p] * (size_t)g + (size_t)centers[0]];
        }
        while (nc < k) {
            double prob[ZXN_MAX_GRID];
            double total = 0.0;
            for (int p = 0; p < P; p++) {
                prob[p] = wp[p] * dmin[p];
                total += prob[p];
            }
            if (total <= 0.0)
                break;
            for (int p = 0; p < P; p++) prob[p] /= total;
            int idx = zxn_rng_weighted(&rng, prob, P);
            if (idx < 0) break;
            int nxt = present[idx];
            centers[nc++] = nxt;
            for (int p = 0; p < P; p++) {
                double dd = d[(size_t)present[p] * (size_t)g + (size_t)nxt];
                if (dd < dmin[p]) dmin[p] = dd;
            }
        }
        while (nc < k) {
            int idx = nc < P ? nc : P - 1;
            centers[nc] = present[idx];
            nc++;
        }
        /* Lloyd iterations with medoid update */
        for (int it = 0; it < 60; it++) {
            int assign[ZXN_MAX_GRID];
            for (int p = 0; p < P; p++) {
                const double *row = d + (size_t)present[p] * (size_t)g;
                int best = 0;
                double bd = row[centers[0]];
                for (int c = 1; c < nc; c++) {
                    double dd = row[centers[c]];
                    if (dd < bd) { bd = dd; best = c; }
                }
                assign[p] = best;
            }
            /* fix duplicate / empty clusters */
            {
                int used[ZXN_MAX_GRID];
                memset(used, 0, sizeof(int) * (size_t)g);
                int bad[ZXN_MAX_GRID], nbad = 0;
                int empty[ZXN_MAX_GRID];
                memset(empty, 0, sizeof(empty));
                for (int p = 0; p < P; p++) empty[assign[p]] = 1;
                for (int c = 0; c < nc; c++) {
                    if (used[centers[c]] || !empty[c])
                        bad[nbad++] = c;
                    else
                        used[centers[c]] = 1;
                }
                if (nbad > 0) {
                    double err[ZXN_MAX_GRID];
                    for (int p = 0; p < P; p++) {
                        const double *row = d + (size_t)present[p] * (size_t)g;
                        double mn = row[centers[0]];
                        for (int c = 1; c < nc; c++)
                            if (row[centers[c]] < mn) mn = row[centers[c]];
                        err[p] = wp[p] * mn;
                    }
                    for (int b = 0; b < nbad; b++) {
                        int c = bad[b];
                        for (int p = 0; p < P; p++) {
                            int j = -1;
                            double best = -1.0;
                            for (int t = 0; t < P; t++) {
                                if (err[t] > best) { best = err[t]; j = t; }
                            }
                            if (j < 0) break;
                            err[j] = -1.0;
                            int cand = present[j];
                            if (!used[cand]) {
                                centers[c] = cand;
                                used[cand] = 1;
                                break;
                            }
                        }
                    }
                    for (int p = 0; p < P; p++) {
                        const double *row = d + (size_t)present[p] * (size_t)g;
                        int best = 0;
                        double bd = row[centers[0]];
                        for (int c = 1; c < nc; c++) {
                            double dd = row[centers[c]];
                            if (dd < bd) { bd = dd; best = c; }
                        }
                        assign[p] = best;
                    }
                }
            }
            int newc[ZXN_MAX_GRID];
            memcpy(newc, centers, sizeof(int) * (size_t)nc);
            for (int c = 0; c < nc; c++) {
                double cost[ZXN_MAX_GRID];
                int any = 0;
                memset(cost, 0, sizeof(double) * (size_t)g);
                for (int p = 0; p < P; p++) {
                    if (assign[p] != c)
                        continue;
                    any = 1;
                    const double *row = d + (size_t)present[p] * (size_t)g;
                    for (int gg = 0; gg < g; gg++)
                        cost[gg] += wp[p] * row[gg];
                }
                if (any)
                    newc[c] = region_argmin(cost, g);
            }
            int same = 1;
            for (int c = 0; c < nc; c++)
                if (newc[c] != centers[c]) { same = 0; break; }
            memcpy(centers, newc, sizeof(int) * (size_t)nc);
            if (same)
                break;
        }
        double cost = 0.0;
        for (int p = 0; p < P; p++) {
            const double *row = d + (size_t)present[p] * (size_t)g;
            double mn = row[centers[0]];
            for (int c = 1; c < nc; c++)
                if (row[centers[c]] < mn) mn = row[centers[c]];
            cost += wp[p] * mn;
        }
        if (cost < best_cost) {
            best_cost = cost;
            best_n = nc;
            memcpy(best_centers, centers, sizeof(int) * (size_t)nc);
        }
    }
    free(d);
    free(wp);

    /* unique, sort by luma */
    int uniq[ZXN_MAX_GRID], un = 0;
    for (int i = 0; i < best_n; i++) {
        int c = best_centers[i];
        int dup = 0;
        for (int j = 0; j < un; j++)
            if (uniq[j] == c) { dup = 1; break; }
        if (!dup) uniq[un++] = c;
    }
    for (int i = 1; i < un; i++) {
        int cur = uniq[i];
        int j = i;
        while (j > 0 && luma(grid[uniq[j - 1]]) > luma(grid[cur])) {
            uniq[j] = uniq[j - 1];
            j--;
        }
        uniq[j] = cur;
    }
    for (int i = 0; i < un; i++)
        out[i] = grid[uniq[i]];
    *out_n = un;
    return 0;
}

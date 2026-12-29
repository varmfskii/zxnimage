#include "retro_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int build_cube_palette(const rgb_t *img, int size, int bits,
                           retro_metric_t metric, double weight_power,
                           unsigned seed, rgba_t *out, int *out_n)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "build_cube_palette(img=%p, size=%d, bits=%d, metric=%d, weight_power=%g, seed=%u, out=%p, out_n=%p)\n",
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
    int g = zxn_grid_size(bits);
    if (!out || !out_n || !zxn_metric_valid(metric) || (bits != 8 && bits != 9) ||
        !isfinite(weight_power))
        return -1;
    if (size < 1 || size > RETRO_MAX_PALETTE_SIZE)
        return -1;
    zxn_make_grid(bits, grid);
    zxn_grid_histogram(img, bits, w);
    double wtotal = 0.0;
    for (int i = 0; i < g; i++) {
        wtotal += w[i];
        if (w[i] > 0.0) present[P++] = i;
    }
    if (P == 0) { *out_n = 0; return 0; }
    if (P <= size) {
        int idx[ZXN_MAX_GRID];
        for (int i = 0; i < P; i++) idx[i] = present[i];
        for (int i = 1; i < P; i++) {
            int cur = idx[i];
            int j = i;
            while (j > 0 && luma(grid[idx[j - 1]]) > luma(grid[cur])) {
                idx[j] = idx[j - 1];
                j--;
            }
            idx[j] = cur;
        }
        for (int i = 0; i < P; i++) out[i] = grid[idx[i]];
        *out_n = P;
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

    /* robust box trim quantiles */
    double trim = 0.005;
    int lo[3], hi[3];
    for (int ch = 0; ch < 3; ch++) {
        int vals[ZXN_MAX_GRID], order[ZXN_MAX_GRID];
        for (int i = 0; i < g; i++)
            vals[i] = ch == 0 ? grid[i].p[R] : (ch == 1 ? grid[i].p[G] : grid[i].p[B]);
        stable_argsort_int(vals, g, order);
        double cum[ZXN_MAX_GRID];
        double acc = 0.0;
        for (int i = 0; i < g; i++) {
            acc += w[order[i]] / wtotal;
            cum[i] = acc;
        }
        int ilo = 0;
        while (ilo < g - 1 && cum[ilo] < trim) ilo++;
        int ihi = 0;
        while (ihi < g - 1 && cum[ihi] < 1.0 - trim) ihi++;
        lo[ch] = vals[order[ilo]];
        hi[ch] = vals[order[ihi]];
    }

    /* solid colours */
    int solid[ZXN_MAX_GRID], nsolid = 0;
    double min_weight = wtotal * 5e-4;
    for (int p = 0; p < P; p++)
        if (w[present[p]] >= min_weight)
            solid[nsolid++] = present[p];
    int *pool = nsolid > 0 ? solid : present;
    int npool = nsolid > 0 ? nsolid : P;

    int corners[8], ncorners = 0;
    for (int ir = 0; ir < 2; ir++) {
        int r = ir ? hi[0] : lo[0];
        for (int ig = 0; ig < 2; ig++) {
            int gg = ig ? hi[1] : lo[1];
            for (int ib = 0; ib < 2; ib++) {
                int b = ib ? hi[2] : lo[2];
                int best = pool[0];
                long best_d = -1;
                for (int k = 0; k < npool; k++) {
                    rgba_t c = grid[pool[k]];
                    long dr = (long)c.p[R] - r, dg = (long)c.p[G] - gg, db = (long)c.p[B] - b;
                    long dd = dr * dr + dg * dg + db * db;
                    if (best_d < 0 || dd < best_d) { best_d = dd; best = pool[k]; }
                }
                int dup = 0;
                for (int k = 0; k < ncorners; k++)
                    if (corners[k] == best) { dup = 1; break; }
                if (!dup) corners[ncorners++] = best;
            }
        }
    }

    int centers[ZXN_MAX_GRID], nc = 0;
    if (size <= ncorners) {
        centers[nc++] = corners[0];
        while (nc < size) {
            int best = -1;
            double best_dm = -1.0;
            for (int ci = 0; ci < ncorners; ci++) {
                int c = corners[ci];
                double dm = DBL_MAX;
                for (int j = 0; j < nc; j++) {
                    double dd = d[(size_t)c * (size_t)g + (size_t)centers[j]];
                    if (dd < dm) dm = dd;
                }
                if (dm > best_dm) { best_dm = dm; best = c; }
            }
            if (best < 0) break;
            centers[nc++] = best;
        }
    } else {
        for (int i = 0; i < ncorners; i++) centers[nc++] = corners[i];
        double dmin[ZXN_MAX_GRID];
        for (int p = 0; p < P; p++) {
            double mn = DBL_MAX;
            for (int c = 0; c < nc; c++) {
                double dd = d[(size_t)present[p] * (size_t)g + (size_t)centers[c]];
                if (dd < mn) mn = dd;
            }
            dmin[p] = mn;
        }
        zxn_rng_t rng;
        zxn_rng_seed(&rng, seed);
        while (nc < size) {
            double prob[ZXN_MAX_GRID];
            double total = 0.0;
            for (int p = 0; p < P; p++) {
                prob[p] = wp[p] * dmin[p];
                total += prob[p];
            }
            if (total <= 0.0) break;
            for (int p = 0; p < P; p++) prob[p] /= total;
            int idx = zxn_rng_weighted(&rng, prob, P);
            if (idx < 0) break;
            int nxt = present[idx];
            int exists = 0;
            for (int c = 0; c < nc; c++) if (centers[c] == nxt) { exists = 1; break; }
            if (exists) {
                dmin[idx] = 0.0;
                continue;
            }
            centers[nc++] = nxt;
            for (int p = 0; p < P; p++) {
                double dd = d[(size_t)present[p] * (size_t)g + (size_t)nxt];
                if (dd < dmin[p]) dmin[p] = dd;
            }
        }
        int n_fixed = ncorners;
        for (int it = 0; it < 60; it++) {
            int assign[ZXN_MAX_GRID];
            for (int p = 0; p < P; p++) {
                int best = 0;
                double bd = d[(size_t)present[p] * (size_t)g + (size_t)centers[0]];
                for (int c = 1; c < nc; c++) {
                    double dd = d[(size_t)present[p] * (size_t)g + (size_t)centers[c]];
                    if (dd < bd) { bd = dd; best = c; }
                }
                assign[p] = best;
            }
            int newc[ZXN_MAX_GRID];
            memcpy(newc, centers, sizeof(int) * (size_t)nc);
            for (int c = n_fixed; c < nc; c++) {
                double cost[ZXN_MAX_GRID];
                int any = 0;
                for (int gg = 0; gg < g; gg++) cost[gg] = 0.0;
                for (int p = 0; p < P; p++) {
                    if (assign[p] != c) continue;
                    any = 1;
                    for (int gg = 0; gg < g; gg++)
                        cost[gg] += wp[p] * d[(size_t)present[p] * (size_t)g + (size_t)gg];
                }
                if (!any) continue;
                for (int j = 0; j < nc; j++) {
                    if (j != c) cost[newc[j]] = DBL_MAX;
                }
                int best = 0;
                for (int gg = 1; gg < g; gg++)
                    if (cost[gg] < cost[best]) best = gg;
                newc[c] = best;
            }
            int same = 1;
            for (int c = 0; c < nc; c++)
                if (newc[c] != centers[c]) { same = 0; break; }
            memcpy(centers, newc, sizeof(int) * (size_t)nc);
            if (same) break;
        }
    }

    int uniq[ZXN_MAX_GRID], un = 0;
    for (int i = 0; i < nc; i++) {
        int dup = 0;
        for (int j = 0; j < un; j++) if (uniq[j] == centers[i]) { dup = 1; break; }
        if (!dup) uniq[un++] = centers[i];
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
    int maxout = size < RETRO_MAX_PALETTE_SIZE ? size : RETRO_MAX_PALETTE_SIZE;
    if (un > maxout) un = maxout;
    for (int i = 0; i < un; i++) out[i] = grid[uniq[i]];
    *out_n = un;
    free(d);
    free(wp);
    return 0;
}

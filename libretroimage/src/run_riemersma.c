#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int run_riemersma(int w, int h, size_t total, const double *src_space,
                         const retro_dither_options_t *opt,
                         pick_fn pick, void *pick_ctx, unsigned char *tokens)
{
    const int q = 16;
    double weights[16], hist[16][3];
    double logn = log(1.0 / 16.0);
    double wsum = 0.0;
    pt_t *path = NULL;
    for (int i = 0; i < q; i++) {
        weights[i] = exp(logn * (double)i / (double)(q - 1));
        wsum += weights[i];
    }
    for (int i = 0; i < q; i++) {
        weights[i] = weights[i] / wsum * opt->strength;
        hist[i][0] = hist[i][1] = hist[i][2] = 0.0;
    }
    if (hilbert_order(w, h, &path) != 0)
        return -1;
    for (size_t pi = 0; pi < total; pi++) {
        int x = path[pi].x, y = path[pi].y;
        size_t idx = (size_t)y * (size_t)w + (size_t)x;
        const double *s = src_space + idx * 3;
        double v[3], chosen[3];
        for (int c = 0; c < 3; c++) {
            double add = 0.0;
            for (int i = 0; i < q; i++)
                add += weights[i] * hist[i][c];
            v[c] = clampd(s[c] + add, s[c] - opt->error_clamp, s[c] + opt->error_clamp);
        }
        tokens[idx] = (unsigned char)pick(pick_ctx, idx, v, chosen);
        for (int c = q - 1; c >= 1; c--) {
            hist[c][0] = hist[c - 1][0];
            hist[c][1] = hist[c - 1][1];
            hist[c][2] = hist[c - 1][2];
        }
        hist[0][0] = v[0] - chosen[0];
        hist[0][1] = v[1] - chosen[1];
        hist[0][2] = v[2] - chosen[2];
    }
    free(path);
    return 0;
}

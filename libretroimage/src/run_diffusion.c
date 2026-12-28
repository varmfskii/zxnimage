#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int run_diffusion(int w, int h, const double *src_space,
                         const retro_dither_options_t *opt, const nkernel_t *ker,
                         pick_fn pick, void *pick_ctx, unsigned char *tokens)
{
    int pw = w + 4;
    double *buf = calloc((size_t)(h + 2) * (size_t)pw * 3, sizeof(*buf));
    if (!buf)
        return -1;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            size_t si = (size_t)y * (size_t)w + (size_t)x;
            for (int c = 0; c < 3; c++)
                buf[((size_t)y * (size_t)pw + (size_t)(x + 2)) * 3 + c] = src_space[si * 3 + c];
        }
    for (int y = 0; y < h; y++) {
        int right = (y % 2 == 0) || !opt->serpentine;
        int start = right ? 0 : w - 1;
        int end = right ? w : -1;
        int dir = right ? 1 : -1;
        for (int x = start; x != end; x += dir) {
            size_t si = (size_t)y * (size_t)w + (size_t)x;
            const double *s = src_space + si * 3;
            double v[3], chosen[3];
            for (int c = 0; c < 3; c++) {
                double acc = buf[((size_t)y * (size_t)pw + (size_t)(x + 2)) * 3 + c];
                v[c] = clampd(acc, s[c] - opt->error_clamp, s[c] + opt->error_clamp);
            }
            tokens[si] = (unsigned char)pick(pick_ctx, si, v, chosen);
            double err[3] = {v[0] - chosen[0], v[1] - chosen[1], v[2] - chosen[2]};
            for (int t = 0; t < ker->ntaps; t++) {
                int nx = x + ker->taps[t].dx * dir;
                int ny = y + ker->taps[t].dy;
                if (nx < 0 || nx >= w || ny >= h) continue;
                double wgt = ker->taps[t].w / ker->div * opt->strength;
                size_t ti = ((size_t)ny * (size_t)pw + (size_t)(nx + 2)) * 3;
                buf[ti + 0] += err[0] * wgt;
                buf[ti + 1] += err[1] * wgt;
                buf[ti + 2] += err[2] * wgt;
            }
        }
    }
    free(buf);
    return 0;
}

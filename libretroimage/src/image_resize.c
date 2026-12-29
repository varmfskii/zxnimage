#include "retro_internal.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int image_resize(const rgb_t *src, int w, int h, rgb_t *out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "image_resize(src=%p, w=%d, h=%d, out=%p)\n",
                (const void *)src,
                w,
                h,
                (const void *)out);
    rgb_t dst;
    if (!src || !src->dat || !out || w <= 0 || h <= 0 || src->x <= 0 || src->y <= 0)
        return -1;
    dst = image_alloc(w, h);
    if (!dst.dat)
        return -1;
    for (int y = 0; y < h; y++) {
        double fy = ((double)y + 0.5) * (double)src->y / (double)h - 0.5;
        int y0 = (int)floor(fy);
        double wy = fy - (double)y0;
        int y1 = y0 + 1;
        if (y0 < 0) { y0 = 0; wy = 0.0; }
        if (y1 >= src->y) { y1 = src->y - 1; }
        if (y0 >= src->y) { y0 = src->y - 1; wy = 0.0; }
        for (int x = 0; x < w; x++) {
            double fx = ((double)x + 0.5) * (double)src->x / (double)w - 0.5;
            int x0 = (int)floor(fx);
            double wx = fx - (double)x0;
            int x1 = x0 + 1;
            rgba_t p00, p10, p01, p11, top, bot, res;
            if (x0 < 0) { x0 = 0; wx = 0.0; }
            if (x1 >= src->x) { x1 = src->x - 1; }
            if (x0 >= src->x) { x0 = src->x - 1; wx = 0.0; }
            p00 = src->dat[0][(size_t)y0 * (size_t)src->x + (size_t)x0];
            p10 = src->dat[0][(size_t)y0 * (size_t)src->x + (size_t)x1];
            p01 = src->dat[0][(size_t)y1 * (size_t)src->x + (size_t)x0];
            p11 = src->dat[0][(size_t)y1 * (size_t)src->x + (size_t)x1];
            top.p[R] = (uint8_t)rint((1.0 - wx) * p00.p[R] + wx * p10.p[R]);
            top.p[G] = (uint8_t)rint((1.0 - wx) * p00.p[G] + wx * p10.p[G]);
            top.p[B] = (uint8_t)rint((1.0 - wx) * p00.p[B] + wx * p10.p[B]);
            bot.p[R] = (uint8_t)rint((1.0 - wx) * p01.p[R] + wx * p11.p[R]);
            bot.p[G] = (uint8_t)rint((1.0 - wx) * p01.p[G] + wx * p11.p[G]);
            bot.p[B] = (uint8_t)rint((1.0 - wx) * p01.p[B] + wx * p11.p[B]);
            res.p[R] = (uint8_t)rint((1.0 - wy) * top.p[R] + wy * bot.p[R]);
            res.p[G] = (uint8_t)rint((1.0 - wy) * top.p[G] + wy * bot.p[G]);
            res.p[B] = (uint8_t)rint((1.0 - wy) * top.p[B] + wy * bot.p[B]);
            res.p[A] = 255;
            dst.dat[0][(size_t)y * (size_t)w + (size_t)x] = res;
        }
    }
    *out = dst;
    return 0;
}

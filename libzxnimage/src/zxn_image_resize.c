#include "zxn_internal.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int zxn_image_resize(const zxn_image_t *src, int w, int h, zxn_image_t *out)
{
    zxn_image_t dst;
    if (!src || !src->px || !out || w <= 0 || h <= 0 || src->w <= 0 || src->h <= 0)
        return -1;
    dst = zxn_image_alloc(w, h);
    if (!dst.px)
        return -1;
    for (int y = 0; y < h; y++) {
        double fy = ((double)y + 0.5) * (double)src->h / (double)h - 0.5;
        int y0 = (int)floor(fy);
        double wy = fy - (double)y0;
        int y1 = y0 + 1;
        if (y0 < 0) { y0 = 0; wy = 0.0; }
        if (y1 >= src->h) { y1 = src->h - 1; }
        if (y0 >= src->h) { y0 = src->h - 1; wy = 0.0; }
        for (int x = 0; x < w; x++) {
            double fx = ((double)x + 0.5) * (double)src->w / (double)w - 0.5;
            int x0 = (int)floor(fx);
            double wx = fx - (double)x0;
            int x1 = x0 + 1;
            zxn_rgb_t p00, p10, p01, p11, top, bot, res;
            if (x0 < 0) { x0 = 0; wx = 0.0; }
            if (x1 >= src->w) { x1 = src->w - 1; }
            if (x0 >= src->w) { x0 = src->w - 1; wx = 0.0; }
            p00 = src->px[(size_t)y0 * (size_t)src->w + (size_t)x0];
            p10 = src->px[(size_t)y0 * (size_t)src->w + (size_t)x1];
            p01 = src->px[(size_t)y1 * (size_t)src->w + (size_t)x0];
            p11 = src->px[(size_t)y1 * (size_t)src->w + (size_t)x1];
            top.r = (uint8_t)rint((1.0 - wx) * p00.r + wx * p10.r);
            top.g = (uint8_t)rint((1.0 - wx) * p00.g + wx * p10.g);
            top.b = (uint8_t)rint((1.0 - wx) * p00.b + wx * p10.b);
            bot.r = (uint8_t)rint((1.0 - wx) * p01.r + wx * p11.r);
            bot.g = (uint8_t)rint((1.0 - wx) * p01.g + wx * p11.g);
            bot.b = (uint8_t)rint((1.0 - wx) * p01.b + wx * p11.b);
            res.r = (uint8_t)rint((1.0 - wy) * top.r + wy * bot.r);
            res.g = (uint8_t)rint((1.0 - wy) * top.g + wy * bot.g);
            res.b = (uint8_t)rint((1.0 - wy) * top.b + wy * bot.b);
            dst.px[(size_t)y * (size_t)w + (size_t)x] = res;
        }
    }
    *out = dst;
    return 0;
}

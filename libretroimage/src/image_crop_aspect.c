#include "retro_internal.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int image_crop_aspect(const rgb_t *src, int target_w, int target_h,
                          rgb_t *out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "image_crop_aspect(src=%p, target_w=%d, target_h=%d, out=%p)\n",
                (const void *)src,
                target_w,
                target_h,
                (const void *)out);
    int width, height, left = 0, top = 0, new_w, new_h;
    double current_ratio, target_ratio;
    rgb_t dst;
    if (!src || !src->dat || !out || src->x <= 0 || src->y <= 0 ||
        target_w <= 0 || target_h <= 0)
        return -1;
    width = src->x;
    height = src->y;
    current_ratio = (double)width / (double)height;
    target_ratio = (double)target_w / (double)target_h;
    if (fabs(current_ratio - target_ratio) < 1e-6) {
        dst = image_alloc(width, height);
        if (!dst.dat) return -1;
        memcpy(dst.dat[0], src->dat[0], (size_t)width * (size_t)height * sizeof(*dst.dat[0]));
        *out = dst;
        return 0;
    }
    if (current_ratio > target_ratio) {
        new_w = (int)rint(height * target_ratio);
        left = (width - new_w) / 2;
        new_h = height;
    } else {
        new_h = (int)rint(width / target_ratio);
        top = (height - new_h) / 2;
        new_w = width;
    }
    if (new_w <= 0 || new_h <= 0 || new_w > width || new_h > height)
        return -1;
    dst = image_alloc(new_w, new_h);
    if (!dst.dat)
        return -1;
    for (int y = 0; y < new_h; y++)
        for (int x = 0; x < new_w; x++)
            dst.dat[0][(size_t)y * (size_t)new_w + (size_t)x] =
                src->dat[0][(size_t)(y + top) * (size_t)width + (size_t)(x + left)];
    *out = dst;
    return 0;
}

#include "zxnimage3.h"
#include <stdlib.h>

rgb_t fit_rgb(rgb_t src, int w, int h, int flags) {
    rgb_t dst = {0};
    (void)flags;

    if (!src.px || w <= 0 || h <= 0 || src.w <= 0 || src.h <= 0)
        return dst;

    rgba_t *px = calloc((size_t)w * (size_t)h, sizeof(*px));
    if (!px)
        return dst;

    for (int y = 0; y < h; y++) {
        int sy = (y * src.h) / h;
        for (int x = 0; x < w; x++) {
            int sx = (x * src.w) / w;
            px[(size_t)y * (size_t)w + (size_t)x] =
                src.px[(size_t)sy * (size_t)src.w + (size_t)sx];
        }
    }

    dst.w = w;
    dst.h = h;
    dst.px = px;
    return dst;
}

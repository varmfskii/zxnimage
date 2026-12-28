#include "zxn_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int zxn_dither_nibble_packed(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                             const zxn_dither_options_t *opt,
                             uint8_t *packed_out, uint8_t *nibble_grid_out,
                             zxn_image_t *preview_out)
{
    if (!img || !img->px || img->w <= 0 || img->h <= 0 || img->w % 2 != 0 || !packed_out)
        return -1;
    int npal = n < 16 ? n : 16;
    size_t total = (size_t)img->w * (size_t)img->h;
    uint8_t *idx = malloc(total);
    if (!idx) return -1;
    if (dither_palette_impl(img, pal, npal, opt, idx, preview_out) != 0) {
        free(idx);
        return -1;
    }
    int w = img->w, h = img->h, rb = w / 2;
    for (int y = 0; y < h; y++) {
        for (int bx = 0; bx < rb; bx++) {
            uint8_t hi = (uint8_t)(idx[(size_t)y * (size_t)w + (size_t)bx * 2] & 0x0F);
            uint8_t lo = (uint8_t)(idx[(size_t)y * (size_t)w + (size_t)bx * 2 + 1] & 0x0F);
            packed_out[(size_t)y * (size_t)rb + (size_t)bx] = (uint8_t)((hi << 4) | lo);
        }
    }
    if (nibble_grid_out)
        memcpy(nibble_grid_out, idx, total);
    free(idx);
    return 0;
}

#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int dither_nibble_packed(const rgb_t *img, const rgba_t *pal, int n,
                             const retro_dither_options_t *opt,
                             uint8_t *packed_out, uint8_t *nibble_grid_out,
                             rgb_t *preview_out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "dither_nibble_packed(img=%p, pal=%p, n=%d, opt=%p, packed_out=%p, nibble_grid_out=%p, preview_out=%p)\n",
                (const void *)img,
                (const void *)pal,
                n,
                (const void *)opt,
                (const void *)packed_out,
                (const void *)nibble_grid_out,
                (const void *)preview_out);
    if (!img || !img->dat || img->x <= 0 || img->y <= 0 || img->x % 2 != 0 || !packed_out)
        return -1;
    int npal = n < 16 ? n : 16;
    size_t total = (size_t)img->x * (size_t)img->y;
    uint8_t *idx = malloc(total);
    if (!idx) return -1;
    if (dither_palette_impl(img, pal, npal, opt, idx, preview_out) != 0) {
        free(idx);
        return -1;
    }
    int w = img->x, h = img->y, rb = w / 2;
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

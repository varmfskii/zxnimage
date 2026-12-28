#include "zxn_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int zxn_legacy_dither_nibble(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                             const char *mode, double error_clamp,
                             uint8_t *packed_out, uint8_t *nibbles_out,
                             zxn_image_t *preview_out)
{
    if (!img || !img->px || img->w <= 0 || img->h <= 0 || img->w % 2 != 0 || !packed_out)
        return -1;
    uint8_t *grid = nibbles_out ? nibbles_out : malloc((size_t)img->w * (size_t)img->h);
    if (!grid) return -1;
    int rc = legacy_indexed_or_nibble(img, pal, n, mode, error_clamp, 1, grid, preview_out);
    if (rc == 0) {
        int w = img->w, h = img->h, rb = w / 2;
        for (int y = 0; y < h; y++)
            for (int bx = 0; bx < rb; bx++) {
                uint8_t hi = (uint8_t)(grid[(size_t)y * (size_t)w + (size_t)bx * 2] & 0x0F);
                uint8_t lo = (uint8_t)(grid[(size_t)y * (size_t)w + (size_t)bx * 2 + 1] & 0x0F);
                packed_out[(size_t)y * (size_t)rb + (size_t)bx] = (uint8_t)((hi << 4) | lo);
            }
    }
    if (!nibbles_out) free(grid);
    return rc;
}

#include "retro_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int retro_legacy_dither_nibble(const rgb_t *img, const rgba_t *pal, int n,
                             const char *mode, double error_clamp,
                             uint8_t *packed_out, uint8_t *nibbles_out,
                             rgb_t *preview_out)
{
    if (!img || !img->dat || img->x <= 0 || img->y <= 0 || img->x % 2 != 0 || !packed_out)
        return -1;
    uint8_t *grid = nibbles_out ? nibbles_out : malloc((size_t)img->x * (size_t)img->y);
    if (!grid) return -1;
    int rc = legacy_indexed_or_nibble(img, pal, n, mode, error_clamp, 1, grid, preview_out);
    if (rc == 0) {
        int w = img->x, h = img->y, rb = w / 2;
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

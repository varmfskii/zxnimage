#include "retro_internal.h"
#include <string.h>

int pack_nibbles(const uint8_t *nibble_grid, int w, int h, uint8_t *out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "pack_nibbles(nibble_grid=%p, w=%d, h=%d, out=%p)\n",
                (const void *)nibble_grid,
                w,
                h,
                (const void *)out);
    if (!nibble_grid || !out || w <= 0 || h <= 0 || w % 2 != 0)
        return -1;
    int rb = w / 2;
    for (int y = 0; y < h; y++)
        for (int bx = 0; bx < rb; bx++) {
            uint8_t hi = (uint8_t)(nibble_grid[(size_t)y * (size_t)w + (size_t)bx * 2] & 0x0F);
            uint8_t lo = (uint8_t)(nibble_grid[(size_t)y * (size_t)w + (size_t)bx * 2 + 1] & 0x0F);
            out[(size_t)y * (size_t)rb + (size_t)bx] = (uint8_t)((hi << 4) | lo);
        }
    return 0;
}

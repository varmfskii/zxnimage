#include "zxn_internal.h"
#include <string.h>

int pack_sl2_640(const uint8_t *nibble_grid, uint8_t *out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "pack_sl2_640(nibble_grid=%p, out=%p)\n",
                (const void *)nibble_grid,
                (const void *)out);
    if (!nibble_grid || !out)
        return -1;
    for (int x = 0; x < 640; x += 2)
        for (int y = 0; y < 256; y++) {
            uint8_t hi = (uint8_t)(nibble_grid[(size_t)y * 640 + (size_t)x] & 0x0F);
            uint8_t lo = (uint8_t)(nibble_grid[(size_t)y * 640 + (size_t)x + 1] & 0x0F);
            out[(size_t)(x / 2) * 256 + (size_t)y] = (uint8_t)((hi << 4) | lo);
        }
    return 0;
}

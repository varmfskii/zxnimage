#include "zxn_internal.h"
#include <string.h>

int pack_zx_screen(const uint8_t *bitmap_grid, const uint8_t *attr_grid,
                       uint8_t *out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "pack_zx_screen(bitmap_grid=%p, attr_grid=%p, out=%p)\n",
                (const void *)bitmap_grid,
                (const void *)attr_grid,
                (const void *)out);
    if (!bitmap_grid || !attr_grid || !out)
        return -1;
    memset(out, 0, 6912);
    for (int by = 0; by < 24; by++) {
        for (int bx = 0; bx < 32; bx++) {
            const uint8_t *cell = bitmap_grid + ((size_t)by * 32 + (size_t)bx) * 8;
            for (int dy = 0; dy < 8; dy++) {
                int y = by * 8 + dy;
                out[interleaved_offset(y, bx)] = cell[dy];
            }
            out[6144 + (size_t)by * 32 + (size_t)bx] = attr_grid[(size_t)by * 32 + (size_t)bx];
        }
    }
    return 0;
}

#include "zxn_internal.h"
#include <string.h>

int pack_mlt_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows,
                        uint8_t *out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "pack_mlt_screen(bitmap_grid=%p, attr_rows=%p, out=%p)\n",
                (const void *)bitmap_grid,
                (const void *)attr_rows,
                (const void *)out);
    if (!bitmap_grid || !attr_rows || !out)
        return -1;
    memset(out, 0, 12288);
    for (int y = 0; y < 192; y++) {
        int by = y / 8, dy = y % 8;
        for (int bx = 0; bx < 32; bx++) {
            const uint8_t *cell = bitmap_grid + ((size_t)by * 32 + (size_t)bx) * 8;
            out[interleaved_offset(y, bx)] = cell[dy];
            out[6144 + (size_t)y * 32 + (size_t)bx] = attr_rows[(size_t)y * 32 + (size_t)bx];
        }
    }
    return 0;
}

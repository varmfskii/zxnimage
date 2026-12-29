#include "zxn_internal.h"
#include <string.h>

int pack_shc_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows,
                        uint8_t *out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "pack_shc_screen(bitmap_grid=%p, attr_rows=%p, out=%p)\n",
                (const void *)bitmap_grid,
                (const void *)attr_rows,
                (const void *)out);
    if (!bitmap_grid || !attr_rows || !out)
        return -1;
    memset(out, 0, 12288);
    for (int by = 0; by < 24; by++) {
        for (int bx = 0; bx < 32; bx++) {
            const uint8_t *cell = bitmap_grid + ((size_t)by * 32 + (size_t)bx) * 8;
            for (int dy = 0; dy < 8; dy++) {
                int y = by * 8 + dy;
                int off = interleaved_offset(y, bx);
                out[off] = cell[dy];
                out[6144 + off] = attr_rows[(size_t)y * 32 + (size_t)bx];
            }
        }
    }
    return 0;
}

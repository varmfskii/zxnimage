#include "zxn_internal.h"
#include <string.h>

int pack_shr_screen(const uint8_t *linear_bitmap, uint8_t *out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "pack_shr_screen(linear_bitmap=%p, out=%p)\n",
                (const void *)linear_bitmap,
                (const void *)out);
    if (!linear_bitmap || !out)
        return -1;
    memset(out, 0, 12288);
    for (int y = 0; y < 192; y++) {
        int src_row = y * 64;
        for (int pair_idx = 0; pair_idx < 32; pair_idx++) {
            int off = interleaved_offset(y, pair_idx);
            out[off] = linear_bitmap[src_row + pair_idx * 2];
            out[6144 + off] = linear_bitmap[src_row + pair_idx * 2 + 1];
        }
    }
    return 0;
}

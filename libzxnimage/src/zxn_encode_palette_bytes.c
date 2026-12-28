#include "zxn_internal.h"
#include <string.h>

int zxn_encode_palette_bytes(const zxn_rgb_t *pal, int n, int bits,
                             uint8_t *out, size_t *out_len)
{
    if (!pal || !out || (bits != 8 && bits != 9) || n < 1 || n > ZXN_MAX_PALETTE_COLORS)
        return -1;
    size_t pos = 0;
    for (int i = 0; i < n; i++) {
        if (bits == 9) {
            uint8_t b0, b1;
            zxn_rgb_to_9bit_bytes(pal[i], &b0, &b1);
            out[pos++] = b0;
            out[pos++] = b1;
        } else {
            out[pos++] = zxn_rgb_to_8bit_byte(pal[i]);
        }
    }
    if (out_len) *out_len = pos;
    return 0;
}

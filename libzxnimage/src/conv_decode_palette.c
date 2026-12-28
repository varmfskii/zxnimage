#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

int conv_decode_palette(const uint8_t *pal_bytes, size_t pal_len,
                        int n_colors, zxn_rgb_t *out, int *out_n) {
    if (!out || !out_n || n_colors < 1)
        return -1;
    if (pal_len == (size_t)n_colors) {
        for (int i = 0; i < n_colors; i++)
            out[i] = decode_8bit(pal_bytes[i]);
    } else if (pal_len == (size_t)n_colors * 2u) {
        for (int i = 0; i < n_colors; i++)
            out[i] = zxn_9bit_bytes_to_rgb(pal_bytes[2 * i], pal_bytes[2 * i + 1]);
    } else {
        return -1;
    }
    *out_n = n_colors;
    return 0;
}

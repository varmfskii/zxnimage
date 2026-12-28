#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

int decode_indexed_payload(const uint8_t *payload, size_t payload_len,
                                  int w, int h, int nibble,
                                  const zxn_rgb_t *pal, int pal_n,
                                  zxn_image_t *img_out) {
    img_out->w = w;
    img_out->h = h;
    img_out->px = malloc((size_t)w * (size_t)h * sizeof(zxn_rgb_t));
    if (!img_out->px)
        return -1;
    if (nibble) {
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x += 2) {
                size_t idx = (size_t)y * (size_t)(w / 2) + (size_t)(x / 2);
                if (idx >= payload_len)
                    return -1;
                uint8_t b = payload[idx];
                int hi = (b >> 4) & 15;
                int lo = b & 15;
                if (hi >= pal_n || lo >= pal_n)
                    return -1;
                img_out->px[(size_t)y * (size_t)w + (size_t)x] = pal[hi];
                img_out->px[(size_t)y * (size_t)w + (size_t)(x + 1)] = pal[lo];
            }
        }
    } else {
        if (payload_len < (size_t)w * (size_t)h)
            return -1;
        for (size_t i = 0; i < (size_t)w * (size_t)h; i++) {
            uint8_t idx = payload[i];
            if (idx >= pal_n)
                return -1;
            img_out->px[i] = pal[idx];
        }
    }
    return 0;
}

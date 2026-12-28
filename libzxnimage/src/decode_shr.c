#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

int decode_shr(const uint8_t *data, size_t len, const conv_cfg_t *cfg,
                      rgb_t *img_out, rgba_t *pal_out, int *pal_n) {
    (void)cfg;
    if (len < 12288)
        return -1;
    img_out->x = 512;
    img_out->y = 192;
    img_out->dat[0] = malloc((size_t)512 * 192 * sizeof(rgba_t));
    if (!img_out->dat)
        return -1;
    rgba_t pal16[16];
    zxn_classic_16_palette(pal16, (rgba_t){.p = {0, 0, 0, 255}});
    rgba_t ink = pal16[0], paper = pal16[7];
    if (len > 12288) {
        uint8_t attr = data[12288];
        ink = classic_ink(attr, pal16);
        paper = classic_paper(attr, pal16);
    }
    for (int y = 0; y < 192; y++) {
        for (int pair_idx = 0; pair_idx < 32; pair_idx++) {
            int off = ((y & 0xC0) << 5) | ((y & 0x07) << 8) |
                      ((y & 0x38) << 2) | pair_idx;
            uint8_t ev = data[off];
            uint8_t od = data[6144 + off];
            for (int bit = 0; bit < 8; bit++) {
                int x0 = pair_idx * 16 + bit;
                int x1 = pair_idx * 16 + 8 + bit;
                img_out->dat[0][(size_t)y * 512 + (size_t)x0] =
                    (ev & (0x80 >> bit)) ? ink : paper;
                img_out->dat[0][(size_t)y * 512 + (size_t)x1] =
                    (od & (0x80 >> bit)) ? ink : paper;
            }
        }
    }
    if (pal_out && pal_n) {
        pal_out[0] = ink;
        pal_out[1] = paper;
        *pal_n = 2;
    }
    return 0;
}

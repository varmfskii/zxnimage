#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

const uint8_t exp3_levels[8] = {0, 36, 73, 109, 146, 182, 219, 255};

zxn_rgb_t decode_8bit(uint8_t b) {
    return zxn_8bit_byte_to_rgb(b);
}

zxn_rgb_t decode_ulaplus(uint8_t b) {
    uint8_t g3 = (uint8_t)((b >> 5) & 7);
    uint8_t r3 = (uint8_t)((b >> 2) & 7);
    uint8_t b2 = (uint8_t)(b & 3);
    uint8_t b3 = (uint8_t)((b2 << 1) | (b2 >> 1));
    zxn_rgb_t c = {exp3_levels[r3], exp3_levels[g3], exp3_levels[b3]};
    return c;
}

void default_256_palette(zxn_rgb_t *pal) {
    for (int i = 0; i < 256; i++)
        pal[i] = decode_8bit((uint8_t)i);
}

int conv_load_external_palette(const char *path, zxn_rgb_t *out, int *out_n) {
    return conv_palette_load(path, out, ZXN_MAX_PALETTE_COLORS, out_n);
}

zxn_rgb_t classic_ink(uint8_t attr, const zxn_rgb_t pal[16]) {
    int bright = (attr & 0x40) ? 8 : 0;
    return pal[bright | (attr & 7)];
}

zxn_rgb_t classic_paper(uint8_t attr, const zxn_rgb_t pal[16]) {
    int bright = (attr & 0x40) ? 8 : 0;
    return pal[bright | ((attr >> 3) & 7)];
}

int conv_decode(const uint8_t *data, size_t len, const conv_cfg_t *cfg,
                zxn_image_t *img_out, zxn_rgb_t *pal_out, int *pal_n) {
    if (!data || !cfg || !img_out)
        return -1;
    memset(img_out, 0, sizeof(*img_out));
    switch (cfg->fmt) {
    case FMT_SCR:
    case FMT_SHC:
    case FMT_MLT:
    case FMT_MC:
        return decode_attr_format(data, len, cfg, img_out, pal_out, pal_n);
    case FMT_SHR:
        return decode_shr(data, len, cfg, img_out, pal_out, pal_n);
    case FMT_NXI:
    case FMT_SL2:
    case FMT_SLR:
    case FMT_RAD:
        return decode_next(data, len, cfg, img_out, pal_out, pal_n);
    default:
        return -1;
    }
}

#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

int decode_attr_format(const uint8_t *data, size_t len,
                              const conv_cfg_t *cfg, zxn_image_t *img_out,
                              zxn_rgb_t *pal_out, int *pal_n) {
    size_t base = cfg->fmt == FMT_SCR ? 6912 : 12288;
    if (len < base)
        return -1;
    const uint8_t *ext = data + base;
    size_t ext_len = len - base;

    zxn_rgb_t defpal[16];
    zxn_classic_16_palette(defpal, (zxn_rgb_t){0, 0, 0});
    zxn_rgb_t pal[ZXN_MAX_PALETTE_COLORS];
    int pal_used = 16;
    int mode = 0; /* 0 classic, 1 ulaplus, 2 ulanext */
    int ink_n = 0, paper_n = 0, bits = 8;
    uint8_t mask = 0;
    memset(pal, 0, sizeof(pal));
    memcpy(pal, defpal, sizeof(defpal));

    if (cfg->pal_in_path) {
        if (conv_load_external_palette(cfg->pal_in_path, pal, &pal_used) != 0)
            return -1;
    }

    if (ext_len > 0) {
        int is_ulanext = 0;
        if (zxn_ulanext_tier(ext[0], &ink_n, &paper_n) == 0) {
            size_t one = (size_t)ink_n + (ext[0] == 0xFF ? 1u : (size_t)paper_n);
            size_t two = (size_t)ink_n * 2u +
                         (ext[0] == 0xFF ? 1u : (size_t)paper_n * 2u);
            if (ext_len - 1 == one) {
                is_ulanext = 1;
                bits = 8;
            } else if (ext_len - 1 == two) {
                is_ulanext = 1;
                bits = 9;
            }
        }
        if (is_ulanext) {
            mode = 2;
            mask = ext[0];
            int n_pal = ink_n + paper_n;
            const uint8_t *pb = ext + 1;
            if (!cfg->pal_in_path) {
                if (bits == 8) {
                    for (int i = 0; i < ink_n; i++)
                        pal[i] = decode_8bit(pb[i]);
                    if (mask == 0xFF) {
                        pal[256] = decode_8bit(pb[256]);
                    } else {
                        for (int j = 0; j < paper_n; j++)
                            pal[ink_n + j] = decode_8bit(pb[ink_n + j]);
                    }
                } else {
                    for (int i = 0; i < ink_n; i++)
                        pal[i] = zxn_9bit_bytes_to_rgb(pb[2 * i], pb[2 * i + 1]);
                    if (mask == 0xFF) {
                        pal[256] = decode_8bit(pb[2 * 256]);
                    } else {
                        const uint8_t *pp = pb + (size_t)ink_n * 2;
                        for (int j = 0; j < paper_n; j++)
                            pal[ink_n + j] =
                                zxn_9bit_bytes_to_rgb(pp[2 * j], pp[2 * j + 1]);
                    }
                }
                pal_used = n_pal;
            }
        } else if (ext_len == 64) {
            mode = 1;
            if (!cfg->pal_in_path) {
                for (int i = 0; i < 64; i++)
                    pal[i] = decode_ulaplus(ext[i]);
                pal_used = 64;
            } else {
                mode = 1;
            }
        } else {
            return -1;
        }
    }

    img_out->w = 256;
    img_out->h = 192;
    img_out->px = malloc((size_t)256 * 192 * sizeof(zxn_rgb_t));
    if (!img_out->px)
        return -1;

    int shift = 0;
    if (mode == 2) {
        int v = ink_n;
        while (v > 1) {
            shift++;
            v >>= 1;
        }
    }
    for (int y = 0; y < 192; y++) {
        int by = y / 8, dy = y % 8;
        for (int bx = 0; bx < 32; bx++) {
            int off;
            uint8_t attr;
            if (cfg->fmt == FMT_SCR) {
                off = ((y & 0xC0) << 5) | ((y & 0x07) << 8) |
                      ((y & 0x38) << 2) | bx;
                attr = data[6144 + (size_t)by * 32 + (size_t)bx];
            } else if (cfg->fmt == FMT_SHC) {
                off = ((y & 0xC0) << 5) | ((y & 0x07) << 8) |
                      ((y & 0x38) << 2) | bx;
                attr = data[6144 + (size_t)off];
            } else if (cfg->fmt == FMT_MLT) {
                off = ((y & 0xC0) << 5) | ((y & 0x07) << 8) |
                      ((y & 0x38) << 2) | bx;
                attr = data[6144 + (size_t)y * 32 + (size_t)bx];
            } else {
                off = y * 32 + bx;
                attr = data[6144 + (size_t)off];
            }
            (void)by;
            (void)dy;
            uint8_t bits_byte = data[off];
            zxn_rgb_t ink, paper;
            if (mode == 0) {
                if (pal_used < 16)
                    return -1;
                ink = classic_ink(attr, pal);
                paper = classic_paper(attr, pal);
            } else if (mode == 1) {
                int m = (attr & 0xC0) >> 2;
                int ii = m | (attr & 7);
                int pi = m | 8 | ((attr & 0x38) >> 3);
                if (pal_used < 64)
                    return -1;
                ink = pal[ii];
                paper = pal[pi];
            } else {
                int ii = attr & (ink_n - 1);
                int pi = ink_n + ((attr & (~(ink_n - 1) & 0xFF)) >> shift);
                if (pal_used < ink_n + paper_n)
                    return -1;
                ink = pal[ii];
                paper = pal[pi];
            }
            for (int bit = 0; bit < 8; bit++) {
                int x = bx * 8 + bit;
                int set = (bits_byte & (0x80 >> bit)) != 0;
                img_out->px[(size_t)y * 256 + (size_t)x] = set ? ink : paper;
            }
        }
    }
    if (pal_out && pal_n) {
        int n = pal_used < ZXN_MAX_PALETTE_COLORS ? pal_used : ZXN_MAX_PALETTE_COLORS;
        memcpy(pal_out, pal, sizeof(zxn_rgb_t) * (size_t)n);
        *pal_n = n;
    }
    (void)mask;
    return 0;
}

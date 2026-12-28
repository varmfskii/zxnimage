#include "conv.h"
#include <stdlib.h>
#include <string.h>

static const uint8_t exp3_levels[8] = {0, 36, 73, 109, 146, 182, 219, 255};

static zxn_rgb_t decode_8bit(uint8_t b) {
    return zxn_8bit_byte_to_rgb(b);
}

static zxn_rgb_t decode_ulaplus(uint8_t b) {
    uint8_t g3 = (uint8_t)((b >> 5) & 7);
    uint8_t r3 = (uint8_t)((b >> 2) & 7);
    uint8_t b2 = (uint8_t)(b & 3);
    uint8_t b3 = (uint8_t)((b2 << 1) | (b2 >> 1));
    zxn_rgb_t c = {exp3_levels[r3], exp3_levels[g3], exp3_levels[b3]};
    return c;
}

static void default_256_palette(zxn_rgb_t *pal) {
    for (int i = 0; i < 256; i++)
        pal[i] = decode_8bit((uint8_t)i);
}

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

int conv_load_external_palette(const char *path, zxn_rgb_t *out, int *out_n) {
    return conv_palette_load(path, out, ZXN_MAX_PALETTE_COLORS, out_n);
}

static int apply_external_or_palette(const conv_cfg_t *cfg, const uint8_t *data,
                                     size_t len, int n_colors, zxn_rgb_t *pal,
                                     int *pal_n) {
    if (cfg->pal_in_path) {
        if (conv_load_external_palette(cfg->pal_in_path, pal, pal_n) != 0)
            return -1;
        return 0;
    }
    if (len == 0) {
        if (n_colors == 256)
            default_256_palette(pal);
        else if (n_colors == 16)
            default_256_palette(pal); /* first 16 entries are used */
        else
            return -1;
        *pal_n = n_colors;
        return 0;
    }
    return conv_decode_palette(data, len, n_colors, pal, pal_n);
}

static zxn_rgb_t classic_ink(uint8_t attr, const zxn_rgb_t pal[16]) {
    int bright = (attr & 0x40) ? 8 : 0;
    return pal[bright | (attr & 7)];
}

static zxn_rgb_t classic_paper(uint8_t attr, const zxn_rgb_t pal[16]) {
    int bright = (attr & 0x40) ? 8 : 0;
    return pal[bright | ((attr >> 3) & 7)];
}

static int decode_attr_format(const uint8_t *data, size_t len,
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

static int decode_shr(const uint8_t *data, size_t len, const conv_cfg_t *cfg,
                      zxn_image_t *img_out, zxn_rgb_t *pal_out, int *pal_n) {
    (void)cfg;
    if (len < 12288)
        return -1;
    img_out->w = 512;
    img_out->h = 192;
    img_out->px = malloc((size_t)512 * 192 * sizeof(zxn_rgb_t));
    if (!img_out->px)
        return -1;
    zxn_rgb_t pal16[16];
    zxn_classic_16_palette(pal16, (zxn_rgb_t){0, 0, 0});
    zxn_rgb_t ink = pal16[0], paper = pal16[7];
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
                img_out->px[(size_t)y * 512 + (size_t)x0] =
                    (ev & (0x80 >> bit)) ? ink : paper;
                img_out->px[(size_t)y * 512 + (size_t)x1] =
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

static int decode_indexed_payload(const uint8_t *payload, size_t payload_len,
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

static int decode_next(const uint8_t *data, size_t len, const conv_cfg_t *cfg,
                       zxn_image_t *img_out, zxn_rgb_t *pal_out, int *pal_n) {
    zxn_rgb_t pal[ZXN_MAX_PALETTE_COLORS];
    int n = 0;
    const uint8_t *payload = data;
    size_t payload_len = 0;
    int w = 256, h = 192, nibble = 0;
    int sl2_mode = 0;
    size_t pal_len = 0;

    if (cfg->fmt == FMT_NXI) {
        if (len == 49152) {
            pal_len = 0;
            payload_len = 49152;
        } else if (len == 49152 + 256 || len == 49152 + 512) {
            pal_len = len - 49152;
            payload = data + pal_len;
            payload_len = 49152;
        } else {
            return -1;
        }
        w = 256;
        h = 192;
        if (apply_external_or_palette(cfg, data, pal_len, 256, pal, &n) != 0)
            return -1;
    } else if (cfg->fmt == FMT_SLR) {
        if (len != 12288 && len != 12288 + 256 && len != 12288 + 512)
            return -1;
        pal_len = len - 12288;
        payload_len = 12288;
        w = 128;
        h = 96;
        if (apply_external_or_palette(cfg, data + 12288, pal_len, 256, pal, &n) != 0)
            return -1;
    } else if (cfg->fmt == FMT_RAD) {
        if (len != 6144 && len != 6144 + 16 && len != 6144 + 32)
            return -1;
        pal_len = len - 6144;
        payload_len = 6144;
        w = 128;
        h = 96;
        nibble = 1;
        if (apply_external_or_palette(cfg, data + 6144, pal_len, 16, pal, &n) != 0)
            return -1;
    } else { /* FMT_SL2 */
        int choose = cfg->sl2_res;
        if (choose == 0) {
            if (len == 81920 + 16 || len == 81920 + 32 ||
                len == 81936 || len == 81952)
                choose = 2;
            else if (len >= 49152 && len <= 49152 + 512 &&
                     (len == 49152 || len == 49152 + 256 || len == 49152 + 512))
                choose = 0;
            else if (len == 81920 + 256 || len == 81920 + 512 || len == 81920)
                choose = 1;
            else
                return -1;
        }
        sl2_mode = choose;
        if (choose == 1) {
            w = 320;
            h = 256;
            payload_len = 81920;
            if (len != 81920 && len != 81920 + 256 && len != 81920 + 512)
                return -1;
            pal_len = len - 81920;
            if (apply_external_or_palette(cfg, data + 81920, pal_len, 256,
                                          pal, &n) != 0)
                return -1;
        } else if (choose == 2) {
            w = 640;
            h = 256;
            nibble = 1;
            payload_len = 81920;
            if (len != 81920 && len != 81920 + 16 && len != 81920 + 32)
                return -1;
            pal_len = len - 81920;
            if (apply_external_or_palette(cfg, data + 81920, pal_len, 16,
                                          pal, &n) != 0)
                return -1;
        } else {
            w = 256;
            h = 192;
            payload_len = 49152;
            if (len != 49152 && len != 49152 + 256 && len != 49152 + 512)
                return -1;
            pal_len = len - 49152;
            if (apply_external_or_palette(cfg, data + 49152, pal_len, 256,
                                          pal, &n) != 0)
                return -1;
        }
        payload = data;
    }

    if (cfg->fmt == FMT_SL2 && sl2_mode == 1) {
        /* 320x256 column-major payload: byte x*256 + y */
        img_out->w = 320;
        img_out->h = 256;
        img_out->px = malloc((size_t)320 * 256 * sizeof(zxn_rgb_t));
        if (!img_out->px)
            return -1;
        for (int x = 0; x < 320; x++) {
            for (int y = 0; y < 256; y++) {
                uint8_t idx = payload[(size_t)x * 256 + (size_t)y];
                if (idx >= n)
                    return -1;
                img_out->px[(size_t)y * 320 + (size_t)x] = pal[idx];
            }
        }
    } else if (cfg->fmt == FMT_SL2 && sl2_mode == 2) {
        /* 640x256 column-pair nibbles: byte (x/2)*256 + y */
        img_out->w = 640;
        img_out->h = 256;
        img_out->px = malloc((size_t)640 * 256 * sizeof(zxn_rgb_t));
        if (!img_out->px)
            return -1;
        for (int xb = 0; xb < 320; xb++) {
            for (int y = 0; y < 256; y++) {
                uint8_t b = payload[(size_t)xb * 256 + (size_t)y];
                int hi = (b >> 4) & 15;
                int lo = b & 15;
                if (hi >= n || lo >= n)
                    return -1;
                img_out->px[(size_t)y * 640 + (size_t)(xb * 2)] = pal[hi];
                img_out->px[(size_t)y * 640 + (size_t)(xb * 2 + 1)] = pal[lo];
            }
        }
    } else {
        if (decode_indexed_payload(payload, payload_len, w, h, nibble,
                                   pal, n, img_out) != 0)
            return -1;
    }
    if (pal_out && pal_n) {
        memcpy(pal_out, pal, sizeof(zxn_rgb_t) * (size_t)n);
        *pal_n = n;
    }
    return 0;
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

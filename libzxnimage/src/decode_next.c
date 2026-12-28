#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

int decode_next(const uint8_t *data, size_t len, const conv_cfg_t *cfg,
                       rgb_t *img_out, rgba_t *pal_out, int *pal_n) {
    rgba_t pal[ZXN_MAX_PALETTE_COLORS];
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
        img_out->x = 320;
        img_out->y = 256;
        img_out->dat[0] = malloc((size_t)320 * 256 * sizeof(rgba_t));
        if (!img_out->dat)
            return -1;
        for (int x = 0; x < 320; x++) {
            for (int y = 0; y < 256; y++) {
                uint8_t idx = payload[(size_t)x * 256 + (size_t)y];
                if (idx >= n)
                    return -1;
                img_out->dat[0][(size_t)y * 320 + (size_t)x] = pal[idx];
            }
        }
    } else if (cfg->fmt == FMT_SL2 && sl2_mode == 2) {
        /* 640x256 column-pair nibbles: byte (x/2)*256 + y */
        img_out->x = 640;
        img_out->y = 256;
        img_out->dat[0] = malloc((size_t)640 * 256 * sizeof(rgba_t));
        if (!img_out->dat)
            return -1;
        for (int xb = 0; xb < 320; xb++) {
            for (int y = 0; y < 256; y++) {
                uint8_t b = payload[(size_t)xb * 256 + (size_t)y];
                int hi = (b >> 4) & 15;
                int lo = b & 15;
                if (hi >= n || lo >= n)
                    return -1;
                img_out->dat[0][(size_t)y * 640 + (size_t)(xb * 2)] = pal[hi];
                img_out->dat[0][(size_t)y * 640 + (size_t)(xb * 2 + 1)] = pal[lo];
            }
        }
    } else {
        if (decode_indexed_payload(payload, payload_len, w, h, nibble,
                                   pal, n, img_out) != 0)
            return -1;
    }
    if (pal_out && pal_n) {
        memcpy(pal_out, pal, sizeof(rgba_t) * (size_t)n);
        *pal_n = n;
    }
    return 0;
}

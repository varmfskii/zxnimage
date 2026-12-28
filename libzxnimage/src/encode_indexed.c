#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

int encode_indexed(const zxn_image_t *img, const conv_cfg_t *cfg,
                          const ext_pal_t *ext, const char *canon,
                          int use_new, const zxn_dither_options_t *dopt,
                          uint8_t **out, size_t *out_len,
                          zxn_rgb_t *pal_out, int *pal_n) {
    int w = img->w, h = img->h;
    int nibble = (cfg->fmt == FMT_RAD) ||
                 (cfg->fmt == FMT_SL2 && cfg->sl2_res == 2);
    int psize = nibble ? 16 : 256;
    zxn_rgb_t pal[ZXN_MAX_PALETTE_COLORS];
    if (choose_indexed_palette(img, cfg, psize, ext, pal) != 0)
        return -1;

    zxn_image_t preview = {0, 0, NULL};
    zxn_image_t *pv = cfg->preview_path ? &preview : NULL;
    int rc = 0;
    uint8_t *payload = NULL;
    size_t payload_len = 0;

    if (nibble) {
        uint8_t *packed = malloc((size_t)(w / 2) * (size_t)h);
        uint8_t *nib = malloc((size_t)w * (size_t)h);
        if (!packed || !nib) {
            free(packed);
            free(nib);
            return -1;
        }
        if (use_new)
            rc = zxn_dither_nibble_packed(img, pal, psize, dopt, packed, nib, pv);
        else
            rc = zxn_legacy_dither_nibble(img, pal, psize, canon,
                                          (double)cfg->err_clamp, packed, nib, pv);
        if (rc == 0) {
            if (cfg->fmt == FMT_SL2 && cfg->sl2_res == 2) {
                payload_len = 81920;
                payload = malloc(payload_len);
                if (!payload || zxn_pack_sl2_640x256_linear(nib, payload) != 0)
                    rc = -1;
            } else {
                payload_len = (size_t)(w / 2) * (size_t)h;
                payload = malloc(payload_len);
                if (!payload)
                    rc = -1;
                else
                    memcpy(payload, packed, payload_len);
            }
        }
        free(packed);
        free(nib);
    } else {
        uint8_t *indices = malloc((size_t)w * (size_t)h);
        if (!indices)
            return -1;
        if (use_new)
            rc = zxn_dither_indexed_8bit(img, pal, psize, dopt, indices, pv);
        else
            rc = zxn_legacy_dither_indexed(img, pal, psize, canon,
                                           (double)cfg->err_clamp, indices, pv);
        if (rc == 0) {
            if (cfg->fmt == FMT_SL2 && cfg->sl2_res == 1) {
                payload_len = 81920;
                payload = malloc(payload_len);
                if (!payload || zxn_pack_sl2_320x256_linear(indices, payload) != 0)
                    rc = -1;
            } else {
                payload_len = (size_t)w * (size_t)h;
                payload = malloc(payload_len);
                if (!payload)
                    rc = -1;
                else
                    memcpy(payload, indices, payload_len);
            }
        }
        free(indices);
    }
    if (rc != 0) {
        free(payload);
        return -1;
    }
    int pv_live = pv != NULL;
    save_preview(cfg, &preview, &pv_live, &rc);
    if (rc != 0) {
        free(payload);
        return -1;
    }

    int add_prefix = (cfg->fmt == FMT_NXI && cfg->nxi_pal_prefix);
    int add_suffix = (cfg->fmt == FMT_SL2 || cfg->fmt == FMT_SLR ||
                      cfg->fmt == FMT_RAD) && cfg->pal_append;
    int enc_n = (cfg->fmt == FMT_NXI || cfg->fmt == FMT_SL2 ||
                 cfg->fmt == FMT_SLR) && !nibble ? 256 : 16;
    if (cfg->fmt == FMT_SL2 && cfg->sl2_res == 2)
        enc_n = 16;
    if (cfg->fmt == FMT_RAD)
        enc_n = 16;
    if (cfg->fmt == FMT_SLR)
        enc_n = 256;
    if (cfg->fmt == FMT_NXI)
        enc_n = 256;

    int bits = cfg->x9bit ? 9 : 8;
    uint8_t pal_bytes[ZXN_MAX_PALETTE_COLORS * 2];
    size_t pal_bytes_len = 0;
    if (add_prefix || add_suffix) {
        if (zxn_encode_palette_bytes(pal, enc_n, bits, pal_bytes,
                                     &pal_bytes_len) != 0) {
            free(payload);
            return -1;
        }
    }

    size_t cap = payload_len + (add_prefix || add_suffix ? pal_bytes_len : 0);
    uint8_t *buf = malloc(cap);
    if (!buf) {
        free(payload);
        return -1;
    }
    size_t pos = 0;
    if (add_prefix) {
        memcpy(buf + pos, pal_bytes, pal_bytes_len);
        pos += pal_bytes_len;
    }
    memcpy(buf + pos, payload, payload_len);
    pos += payload_len;
    if (add_suffix) {
        memcpy(buf + pos, pal_bytes, pal_bytes_len);
        pos += pal_bytes_len;
    }
    free(payload);
    *out = buf;
    *out_len = pos;
    memcpy(pal_out, pal, sizeof(zxn_rgb_t) * (size_t)enc_n);
    *pal_n = enc_n;
    return 0;
}

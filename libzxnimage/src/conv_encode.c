#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

int prep_image(const zxn_image_t *src, int w, int h, int aw, int ah,
                      zxn_image_t *out) {
    zxn_image_t crop = {0, 0, NULL};
    if (zxn_image_crop_aspect(src, aw, ah, &crop) != 0)
        return -1;
    int rc = zxn_image_resize(&crop, w, h, out);
    zxn_image_free(&crop);
    return rc;
}

zxn_rgb_t quant_for_bits(zxn_rgb_t c, const conv_cfg_t *cfg) {
    return cfg->x9bit ? zxn_quantize_9bit(c) : zxn_quantize_8bit(c);
}

int conv_encode(const zxn_image_t *src, const conv_cfg_t *cfg,
                uint8_t **out, size_t *out_len,
                zxn_rgb_t *pal_out, int *pal_n) {
    if (!src || !src->px || !cfg || !out || !out_len || !pal_out || !pal_n)
        return -1;
    *out = NULL;
    *out_len = 0;
    *pal_n = 0;

    const char *canon = zxn_dither_canonical(cfg->dither_name);
    if (!canon)
        return -1;
    if (cfg->dither_engine == 1 && !zxn_dither_is_legacy(canon))
        return -1;

    ext_pal_t ext;
    memset(&ext, 0, sizeof(ext));
    if (cfg->pal_in_path) {
        if (conv_palette_load(cfg->pal_in_path, ext.pal,
                          ZXN_MAX_PALETTE_COLORS, &ext.n) != 0)
            return -1;
    }

    int w = 256, h = 192, aw = 4, ah = 3;
    if (cfg->fmt == FMT_SHR) {
        w = 512;
        h = 192;
    } else if (cfg->fmt == FMT_SLR || cfg->fmt == FMT_RAD) {
        w = 128;
        h = 96;
    } else if (cfg->fmt == FMT_SL2 && cfg->sl2_res == 1) {
        w = 320;
        h = 256;
        aw = 5;
        ah = 4;
    } else if (cfg->fmt == FMT_SL2 && cfg->sl2_res == 2) {
        w = 640;
        h = 256;
        aw = 5;
        ah = 4;
    }

    zxn_image_t img = {0, 0, NULL};
    if (src->w != w || src->h != h) {
        if (prep_image(src, w, h, aw, ah, &img) != 0)
            return -1;
    } else {
        img = zxn_image_alloc(w, h);
        if (!img.px)
            return -1;
        memcpy(img.px, src->px, (size_t)w * (size_t)h * sizeof(zxn_rgb_t));
    }

    zxn_dither_options_t dopt;
    memset(&dopt, 0, sizeof(dopt));
    int use_new = setup_dither(cfg, canon, &dopt);
    if (use_new < 0) {
        zxn_image_free(&img);
        return -1;
    }

    int rc;
    if (cfg->fmt == FMT_SCR || cfg->fmt == FMT_SHC ||
        cfg->fmt == FMT_MLT || cfg->fmt == FMT_MC) {
        rc = encode_attributes(&img, cfg, &ext, canon, use_new, &dopt,
                               out, out_len, pal_out, pal_n);
    } else if (cfg->fmt == FMT_SHR) {
        rc = encode_shr(&img, cfg, &ext, canon, use_new, &dopt,
                        out, out_len, pal_out, pal_n);
    } else {
        rc = encode_indexed(&img, cfg, &ext, canon, use_new, &dopt,
                            out, out_len, pal_out, pal_n);
    }
    zxn_image_free(&img);
    return rc;
}

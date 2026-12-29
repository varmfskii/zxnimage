#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

int prep_image(const rgb_t *src, int w, int h, int skip_lines,
                      rgb_t *out) {
    rgb_t dst = image_alloc(w, h);
    if (!dst.dat)
        return -1;
    for (int y = 0; y < h; y++) {
        int sy = skip_lines ? y * 2 : y;
        for (int x = 0; x < w; x++) {
            rgba_t px = { .p = { 0, 0, 0, 255 } };
            if (sy < src->y && x < src->x)
                px = src->dat[0][(size_t)sy * (size_t)src->x + (size_t)x];
            dst.dat[0][(size_t)y * (size_t)w + (size_t)x] = px;
        }
    }
    *out = dst;
    return 0;
}

rgba_t quant_for_bits(rgba_t c, const conv_cfg_t *cfg) {
    return cfg->x9bit ? quantize_9bit(c) : quantize_8bit(c);
}

int conv_encode(const rgb_t *src, const conv_cfg_t *cfg,
                uint8_t **out, size_t *out_len,
                rgba_t *pal_out, int *pal_n) {
    if (get_verbose() > 1)
        fprintf(stderr,
                "conv_encode(src=%p, cfg=%p, out=%p, out_len=%p, pal_out=%p, pal_n=%p)\n",
                (const void *)src,
                (const void *)cfg,
                (const void *)out,
                (const void *)out_len,
                (const void *)pal_out,
                (const void *)pal_n);
    if (!src || !src->dat || !cfg || !out || !out_len || !pal_out || !pal_n)
        return -1;
    *out = NULL;
    *out_len = 0;
    *pal_n = 0;

    const char *canon = dither_canonical(cfg->dither_name);
    if (!canon)
        return -1;

    ext_pal_t ext;
    memset(&ext, 0, sizeof(ext));
    if (cfg->pal_in_path) {
        if (conv_palette_load(cfg->pal_in_path, ext.pal,
                          ZXN_MAX_PALETTE_COLORS, &ext.n) != 0)
            return -1;
    }

    int w = 256, h = 192;
    if (cfg->fmt == FMT_SHR) {
        w = 512;
        h = 192;
    } else if (cfg->fmt == FMT_SLR || cfg->fmt == FMT_RAD) {
        w = 128;
        h = 96;
    } else if (cfg->fmt == FMT_SL2 && cfg->sl2_res == 1) {
        w = 320;
        h = 256;
    } else if (cfg->fmt == FMT_SL2 && cfg->sl2_res == 2) {
        w = 640;
        h = 256;
    }

    int skip_lines = cfg->double_y &&
                     (cfg->fmt == FMT_SHR ||
                      (cfg->fmt == FMT_SL2 && cfg->sl2_res == 2));
    rgb_t img = {0};
    int prepared = skip_lines || src->x != w || src->y != h;
    if (prepared) {
        if (prep_image(src, w, h, skip_lines, &img) != 0)
            return -1;
    } else {
        img = image_alloc(w, h);
        if (!img.dat)
            return -1;
        memcpy(img.dat[0], src->dat[0], (size_t)w * (size_t)h * sizeof(rgba_t));
    }

    zxn_dither_options_t dopt;
    memset(&dopt, 0, sizeof(dopt));
    if (setup_dither(cfg, canon, &dopt) != 0) {
        image_free(&img);
        return -1;
    }
    if (cfg->verbose) {
        if (prepared) {
            if (skip_lines)
                fprintf(stderr, "%s: image: %dx%d -> %dx%d (cropped/filled from top-left, every other line)\n",
                        g_prog, src->x, src->y, w, h);
            else
                fprintf(stderr, "%s: image: %dx%d -> %dx%d (cropped/filled from top-left)\n",
                        g_prog, src->x, src->y, w, h);
        } else {
            fprintf(stderr, "%s: image: %dx%d (no change)\n",
                    g_prog, w, h);
        }
        fprintf(stderr, "%s: dither: %s (strength=%g, clamp=%g, linear=%d, serpentine=%d, seed=%u)\n",
                g_prog, dopt.algorithm, dopt.strength, dopt.error_clamp,
                dopt.linear, dopt.serpentine, dopt.seed);
        if (cfg->fmt == FMT_SCR || cfg->fmt == FMT_SHC ||
            cfg->fmt == FMT_MLT || cfg->fmt == FMT_MC) {
            if (cfg->ulanext)
                fprintf(stderr, "%s: palette: ULANext banks\n", g_prog);
            else if (cfg->ulaplus)
                fprintf(stderr, "%s: palette: ULAplus (64 colours)\n", g_prog);
            else
                fprintf(stderr, "%s: palette: classic 16 colours\n", g_prog);
        } else if (cfg->fmt == FMT_SHR) {
            fprintf(stderr, "%s: palette: two colours\n", g_prog);
        } else {
            int nibble = (cfg->fmt == FMT_RAD) ||
                         (cfg->fmt == FMT_SL2 && cfg->sl2_res == 2);
            fprintf(stderr, "%s: palette: indexed, %d colours\n",
                    g_prog, nibble ? 16 : 256);
        }
    }

    int rc;
    if (cfg->fmt == FMT_SCR || cfg->fmt == FMT_SHC ||
        cfg->fmt == FMT_MLT || cfg->fmt == FMT_MC) {
        rc = encode_attributes(&img, cfg, &ext, &dopt,
                               out, out_len, pal_out, pal_n);
    } else if (cfg->fmt == FMT_SHR) {
        rc = encode_shr(&img, cfg, &ext, &dopt,
                        out, out_len, pal_out, pal_n);
    } else {
        rc = encode_indexed(&img, cfg, &ext, &dopt,
                            out, out_len, pal_out, pal_n);
    }
    image_free(&img);
    return rc;
}

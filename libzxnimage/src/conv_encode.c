#include "conv.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    zxn_rgb_t pal[ZXN_MAX_PALETTE_COLORS];
    int n;
    zxn_rgb_t ink[ZXN_MAX_ULA_ENTRIES];
    zxn_rgb_t paper[128];
    int ink_n, paper_n;
    uint8_t ext[600];
    size_t ext_len;
} pal_sel_t;

typedef struct {
    zxn_rgb_t pal[ZXN_MAX_PALETTE_COLORS];
    int n;
} ext_pal_t;

static int prep_image(const zxn_image_t *src, int w, int h, int aw, int ah,
                      zxn_image_t *out) {
    zxn_image_t crop = {0, 0, NULL};
    if (zxn_image_crop_aspect(src, aw, ah, &crop) != 0)
        return -1;
    int rc = zxn_image_resize(&crop, w, h, out);
    zxn_image_free(&crop);
    return rc;
}

static int setup_dither(const conv_cfg_t *cfg, const char *canon,
                        zxn_dither_options_t *dopt) {
    int use_new = cfg->dither_engine == 2 ||
                  (cfg->dither_engine == 0 && !zxn_dither_is_legacy(canon));
    if (use_new) {
        if (zxn_dither_options_init(dopt, canon) != 0)
            return -1;
        dopt->linear = cfg->dither_gamma ? 0 : 1;
        dopt->strength = cfg->dither_strength;
        if (cfg->dither_clamp_set) {
            dopt->error_clamp = cfg->dither_clamp;
        } else if (cfg->err_clamp_set) {
            double ec = (double)cfg->err_clamp / 255.0;
            dopt->error_clamp = ec > 0.0 ? ec : 0.3;
        }
        dopt->seed = cfg->dither_seed;
        return 1;
    }
    return 0;
}

static zxn_rgb_t quant_for_bits(zxn_rgb_t c, const conv_cfg_t *cfg) {
    return cfg->x9bit ? zxn_quantize_9bit(c) : zxn_quantize_8bit(c);
}

static int prepare_attr_palette(const zxn_image_t *img, const conv_cfg_t *cfg,
                                int mode_8x1, const ext_pal_t *ext,
                                pal_sel_t *sel, zxn_attr_ctx_t *ctx,
                                const char *mode_name) {
    memset(sel, 0, sizeof(*sel));
    memset(ctx, 0, sizeof(*ctx));
    zxn_attr_ctx_init(ctx);
    const char *canon = zxn_dither_canonical(cfg->dither_name);
    if (cfg->ulanext) {
        int ink_arg = cfg->ink_colors > 0 ? (int)cfg->ink_colors : -1;
        int pap_arg = cfg->ink_colors > 0 ? -1 :
                      (cfg->pap_colors > 0 ? (int)cfg->pap_colors : -1);
        uint8_t mask = 0;
        if (zxn_resolve_ulanext_mask(ink_arg, pap_arg, &mask) != 0)
            return -1;
        int n_ink = 0, n_paper = 0;
        if (zxn_ulanext_tier(mask, &n_ink, &n_paper) != 0)
            return -1;
        sel->ink_n = n_ink;
        sel->paper_n = n_paper;
        if (ext->n > 0) {
            if (mask == 0xFF) {
                int nb = ext->n < 256 ? ext->n : 256;
                for (int i = 0; i < 256; i++)
                    sel->ink[i] = zxn_quantize_9bit(ext->pal[i % nb]);
                sel->paper[0] = zxn_quantize_8bit(ext->n > 256 ?
                                                  ext->pal[256] : ext->pal[0]);
            } else {
                int ib = ext->n < n_ink ? ext->n : n_ink;
                for (int i = 0; i < n_ink; i++)
                    sel->ink[i] = zxn_quantize_9bit(ext->pal[i % ib]);
                int off = ext->n > n_ink ? n_ink : 0;
                int pb = ext->n - off;
                if (pb > n_paper)
                    pb = n_paper;
                if (pb < 1) {
                    off = 0;
                    pb = ext->n < n_paper ? ext->n : n_paper;
                }
                for (int j = 0; j < n_paper; j++)
                    sel->paper[j] = zxn_quantize_9bit(ext->pal[off + (j % pb)]);
            }
        } else {
            zxn_palette_options_t popt;
            zxn_palette_options_default(&popt);
            popt.size = 256;
            popt.ulanext_mask = mask;
            popt.mode = mode_name;
            popt.bits = cfg->x9bit ? 9 : 8;
            popt.dither = canon;
            popt.method = cfg->ulanext_method;
            popt.metric = cfg->pal_metric;
            popt.beta = cfg->pal_beta;
            popt.weight_power = cfg->pal_weight_power;
            popt.seed = cfg->pal_seed;
            popt.pixel_iters = cfg->pal_pixel_iters;
            popt.exhaustive_paper = cfg->pal_exhaustive_paper;
            popt.paper_shortlist = cfg->pal_paper_shortlist;
            popt.assign = cfg->pal_assign;
            popt.bank_weight_power = cfg->pal_bank_weight_power;
            popt.bank_min_share = cfg->pal_bank_min_share;
            zxn_palette_result_t res;
            memset(&res, 0, sizeof(res));
            if (zxn_choose_palette(img, &popt, &res) != 0)
                return -1;
            int in = res.ink_n < n_ink ? res.ink_n : n_ink;
            int pn = res.paper_n < n_paper ? res.paper_n : n_paper;
            if (in < 1)
                in = 1;
            if (pn < 1)
                pn = 1;
            for (int i = 0; i < n_ink; i++)
                sel->ink[i] = res.ink_bank[i % in];
            for (int j = 0; j < n_paper; j++)
                sel->paper[j] = res.paper_bank[j % pn];
            zxn_palette_result_free(&res);
        }
        int pn = 0;
        for (int i = 0; i < sel->ink_n && pn < ZXN_MAX_PALETTE_COLORS; i++)
            sel->pal[pn++] = sel->ink[i];
        if (mask == 0xFF) {
            if (sel->paper_n > 0 && pn < ZXN_MAX_PALETTE_COLORS)
                sel->pal[pn++] = sel->paper[0];
        } else {
            for (int i = 0; i < sel->paper_n && pn < ZXN_MAX_PALETTE_COLORS; i++)
                sel->pal[pn++] = sel->paper[i];
        }
        sel->n = pn;
        if (zxn_build_ulanext_extension(mask, sel->ink, sel->ink_n,
                                        sel->paper, sel->paper_n,
                                        cfg->x9bit ? 9 : 8, sel->ext,
                                        &sel->ext_len) != 0)
            return -1;
        ctx->ulanext = 1;
        ctx->mask = mask;
        ctx->ink_bank = sel->ink;
        ctx->ink_n = sel->ink_n;
        ctx->paper_bank = sel->paper;
        ctx->paper_n = sel->paper_n;
    } else if (cfg->ulaplus) {
        int base = 64;
        if (ext->n > 0) {
            for (int i = 0; i < 64; i++)
                sel->pal[i] = zxn_quantize_8bit(ext->pal[i % ext->n]);
        } else {
            zxn_palette_options_t popt;
            zxn_palette_options_default(&popt);
            popt.size = 64;
            popt.mode = "scr";
            popt.bits = 8;
            popt.dither = canon;
            popt.method = cfg->pal_method;
            popt.metric = cfg->pal_metric;
            popt.weight_power = cfg->pal_weight_power;
            popt.seed = cfg->pal_seed;
            zxn_palette_result_t res;
            memset(&res, 0, sizeof(res));
            if (zxn_choose_palette(img, &popt, &res) != 0)
                return -1;
            int rn = res.palette_n;
            if (rn < 1)
                rn = 1;
            for (int i = 0; i < base; i++)
                sel->pal[i] = zxn_quantize_8bit(res.palette[i % rn]);
            zxn_palette_result_free(&res);
        }
        sel->n = base;
        ctx->ulaplus = 1;
        memcpy(ctx->ulaplus_palette_64, sel->pal, sizeof(zxn_rgb_t) * 64);
        if (zxn_build_ulaplus_extension(sel->pal, sel->ext) != 0)
            return -1;
        sel->ext_len = 64;
    } else {
        if (ext->n > 0) {
            for (int i = 0; i < 16; i++)
                sel->pal[i] = i < ext->n ? zxn_quantize_9bit(ext->pal[i])
                                         : (zxn_rgb_t){0, 0, 0};
        } else {
            zxn_classic_16_palette(sel->pal, (zxn_rgb_t){0, 0, 0});
        }
        sel->n = 16;
        memcpy(ctx->palette_16, sel->pal, sizeof(zxn_rgb_t) * 16);
    }
    (void)mode_8x1;
    return 0;
}

static int choose_indexed_palette(const zxn_image_t *img, const conv_cfg_t *cfg,
                                  int size, const ext_pal_t *ext,
                                  zxn_rgb_t *pal) {
    if (ext->n > 0) {
        for (int i = 0; i < size; i++)
            pal[i] = quant_for_bits(ext->pal[i % ext->n], cfg);
        return 0;
    }
    zxn_palette_options_t popt;
    zxn_palette_options_default(&popt);
    popt.size = size;
    popt.mode = "scr";
    popt.bits = cfg->x9bit ? 9 : 8;
    popt.dither = zxn_dither_canonical(cfg->dither_name);
    popt.method = cfg->pal_method;
    popt.metric = cfg->pal_metric;
    popt.weight_power = cfg->pal_weight_power;
    popt.seed = cfg->pal_seed;
    zxn_palette_result_t res;
    memset(&res, 0, sizeof(res));
    if (zxn_choose_palette(img, &popt, &res) != 0)
        return -1;
    int rn = res.palette_n;
    for (int i = 0; i < size; i++)
        pal[i] = i < rn ? res.palette[i] : (zxn_rgb_t){0, 0, 0};
    zxn_palette_result_free(&res);
    return 0;
}

static void save_preview(const conv_cfg_t *cfg, zxn_image_t *preview,
                         int *preview_live, int *rc) {
    if (*rc != 0 || !cfg->preview_path)
        return;
    if (!*preview_live) {
        *rc = -1;
        return;
    }
    *rc = zxn_image_save_ppm(cfg->preview_path, preview);
    zxn_image_free(preview);
    *preview_live = 0;
}

static int encode_attributes(const zxn_image_t *img, const conv_cfg_t *cfg,
                             const ext_pal_t *ext, const char *canon,
                             int use_new, const zxn_dither_options_t *dopt,
                             uint8_t **out, size_t *out_len,
                             zxn_rgb_t *pal_out, int *pal_n) {
    int mode_8x1 = cfg->fmt != FMT_SCR;
    pal_sel_t sel;
    zxn_attr_ctx_t ctx;
    const char *mode_name = conv_format_name(cfg->fmt);
    if (prepare_attr_palette(img, cfg, mode_8x1, ext, &sel, &ctx,
                             mode_name) != 0)
        return -1;

    uint8_t attrs[192 * 32], scan[192 * 32], grid[24 * 32 * 8];
    int rows = zxn_choose_attributes(img, &ctx, mode_8x1, attrs);
    if (rows != (mode_8x1 ? 192 : 24))
        return -1;
    if (zxn_expand_attributes_to_scanlines(attrs, rows, mode_8x1, scan) != 0)
        return -1;

    zxn_image_t preview = {0, 0, NULL};
    zxn_image_t *pv = cfg->preview_path ? &preview : NULL;
    int rc;
    if (use_new) {
        rc = zxn_dither_attribute_cells(img, scan, &ctx, dopt, grid, pv);
    } else if (strcmp(canon, "none") == 0 || strcmp(canon, "bayer") == 0) {
        rc = zxn_legacy_dither_ordered_bayer(img, scan, &ctx,
                                             strcmp(canon, "bayer") == 0,
                                             grid, pv);
    } else {
        rc = zxn_legacy_dither_error_diffusion(img, scan, &ctx, canon,
                                               (double)cfg->err_clamp,
                                               grid, pv);
    }
    if (rc != 0)
        return -1;
    int pv_live = pv != NULL;
    save_preview(cfg, &preview, &pv_live, &rc);
    if (rc != 0)
        return -1;

    uint8_t base[12288];
    size_t base_len = 0;
    if (cfg->fmt == FMT_SCR) {
        rc = zxn_pack_zx_screen(grid, attrs, base);
        base_len = 6912;
    } else if (cfg->fmt == FMT_SHC) {
        rc = zxn_pack_shc_screen(grid, attrs, base);
        base_len = 12288;
    } else if (cfg->fmt == FMT_MLT) {
        rc = zxn_pack_mlt_screen(grid, attrs, base);
        base_len = 12288;
    } else {
        rc = zxn_pack_mc_screen(grid, attrs, base);
        base_len = 12288;
    }
    if (rc != 0)
        return -1;

    size_t cap = base_len + sel.ext_len;
    uint8_t *buf = malloc(cap);
    if (!buf)
        return -1;
    memcpy(buf, base, base_len);
    if (sel.ext_len > 0)
        memcpy(buf + base_len, sel.ext, sel.ext_len);
    *out = buf;
    *out_len = cap;
    memcpy(pal_out, sel.pal, sizeof(zxn_rgb_t) * (size_t)sel.n);
    *pal_n = sel.n;
    return 0;
}

static int encode_shr(const zxn_image_t *img, const conv_cfg_t *cfg,
                      const ext_pal_t *ext, const char *canon,
                      int use_new, const zxn_dither_options_t *dopt,
                      uint8_t **out, size_t *out_len,
                      zxn_rgb_t *pal_out, int *pal_n) {
    pal_sel_t sel;
    zxn_attr_ctx_t ctx;
    if (prepare_attr_palette(img, cfg, 0, ext, &sel, &ctx, "scr") != 0)
        return -1;
    zxn_rgb_t paper, ink;
    uint8_t hattr = 0x38;
    int tail = (cfg->ulanext || cfg->ulaplus) ? 1 : 0;
    if (tail) {
        hattr = zxn_choose_shr_two_colors(img, &ctx, &paper, &ink);
    } else {
        zxn_rgb_t pal16[16];
        zxn_classic_16_palette(pal16, (zxn_rgb_t){0, 0, 0});
        paper = pal16[7];
        ink = pal16[0];
        hattr = 0x38;
    }
    uint8_t linear[12288];
    zxn_image_t preview = {0, 0, NULL};
    zxn_image_t *pv = cfg->preview_path ? &preview : NULL;
    int rc;
    if (use_new)
        rc = zxn_dither_shr_two_color(img, paper, ink, dopt, linear, pv);
    else
        rc = zxn_legacy_dither_shr(img, paper, ink, canon,
                                   (double)cfg->err_clamp, linear, pv);
    if (rc != 0)
        return -1;
    int pv_live = pv != NULL;
    save_preview(cfg, &preview, &pv_live, &rc);
    if (rc != 0)
        return -1;

    uint8_t packed[12288];
    if (zxn_pack_shr_screen(linear, packed) != 0)
        return -1;
    uint8_t *buf = malloc((size_t)(12288 + tail));
    if (!buf)
        return -1;
    memcpy(buf, packed, 12288);
    if (tail)
        buf[12288] = hattr;
    *out = buf;
    *out_len = (size_t)(12288 + tail);
    pal_out[0] = paper;
    pal_out[1] = ink;
    *pal_n = 2;
    return 0;
}

static int encode_indexed(const zxn_image_t *img, const conv_cfg_t *cfg,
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

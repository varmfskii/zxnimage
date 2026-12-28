#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

int encode_attributes(const rgb_t *img, const conv_cfg_t *cfg,
                             const ext_pal_t *ext, const char *canon,
                             int use_new, const zxn_dither_options_t *dopt,
                             uint8_t **out, size_t *out_len,
                             rgba_t *pal_out, int *pal_n) {
    int mode_8x1 = cfg->fmt != FMT_SCR;
    pal_sel_t sel;
    zxn_attr_ctx_t ctx;
    const char *mode_name = conv_format_name(cfg->fmt);
    if (prepare_attr_palette(img, cfg, mode_8x1, ext, &sel, &ctx,
                             mode_name) != 0) {
        zxn_attr_ctx_free(&ctx);
        return -1;
    }

    uint8_t attrs[192 * 32], scan[192 * 32], grid[24 * 32 * 8];
    int rows = zxn_choose_attributes(img, &ctx, mode_8x1, attrs);
    if (rows != (mode_8x1 ? 192 : 24))
        { zxn_attr_ctx_free(&ctx); return -1; }
    if (zxn_expand_attributes_to_scanlines(attrs, rows, mode_8x1, scan) != 0)
        { zxn_attr_ctx_free(&ctx); return -1; }

    rgb_t preview = {0};
    rgb_t *pv = cfg->preview_path ? &preview : NULL;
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
        { zxn_attr_ctx_free(&ctx); return -1; }
    int pv_live = pv != NULL;
    save_preview(cfg, &preview, &pv_live, &rc);
    if (rc != 0)
        { zxn_attr_ctx_free(&ctx); return -1; }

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
        { zxn_attr_ctx_free(&ctx); return -1; }

    size_t cap = base_len + sel.ext_len;
    uint8_t *buf = malloc(cap);
    if (!buf)
        { zxn_attr_ctx_free(&ctx); return -1; }
    memcpy(buf, base, base_len);
    if (sel.ext_len > 0)
        memcpy(buf + base_len, sel.ext, sel.ext_len);
    *out = buf;
    *out_len = cap;
    memcpy(pal_out, sel.pal, sizeof(rgba_t) * (size_t)sel.n);
    *pal_n = sel.n;
    zxn_attr_ctx_free(&ctx);
    return 0;
}

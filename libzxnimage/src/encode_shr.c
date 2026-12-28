#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

int encode_shr(const rgb_t *img, const conv_cfg_t *cfg,
                      const ext_pal_t *ext, const char *canon,
                      int use_new, const zxn_dither_options_t *dopt,
                      uint8_t **out, size_t *out_len,
                      rgba_t *pal_out, int *pal_n) {
    pal_sel_t sel;
    zxn_attr_ctx_t ctx;
    if (prepare_attr_palette(img, cfg, 0, ext, &sel, &ctx, "scr") != 0) {
        zxn_attr_ctx_free(&ctx);
        return -1;
    }
    rgba_t paper, ink;
    uint8_t hattr = 0x38;
    int tail = (cfg->ulanext || cfg->ulaplus) ? 1 : 0;
    if (tail) {
        hattr = zxn_choose_shr_two_colors(img, &ctx, &paper, &ink);
    } else {
        rgba_t pal16[16];
        zxn_classic_16_palette(pal16, (rgba_t){.p = {0, 0, 0, 255}});
        paper = pal16[7];
        ink = pal16[0];
        hattr = 0x38;
    }
    uint8_t linear[12288];
    rgb_t preview = {0};
    rgb_t *pv = cfg->preview_path ? &preview : NULL;
    int rc;
    if (use_new)
        rc = zxn_dither_shr_two_color(img, paper, ink, dopt, linear, pv);
    else
        rc = zxn_legacy_dither_shr(img, paper, ink, canon,
                                   (double)cfg->err_clamp, linear, pv);
    if (rc != 0)
        { zxn_attr_ctx_free(&ctx); return -1; }
    int pv_live = pv != NULL;
    save_preview(cfg, &preview, &pv_live, &rc);
    if (rc != 0)
        { zxn_attr_ctx_free(&ctx); return -1; }

    uint8_t packed[12288];
    if (zxn_pack_shr_screen(linear, packed) != 0)
        { zxn_attr_ctx_free(&ctx); return -1; }
    uint8_t *buf = malloc((size_t)(12288 + tail));
    if (!buf)
        { zxn_attr_ctx_free(&ctx); return -1; }
    memcpy(buf, packed, 12288);
    if (tail)
        buf[12288] = hattr;
    *out = buf;
    *out_len = (size_t)(12288 + tail);
    pal_out[0] = paper;
    pal_out[1] = ink;
    *pal_n = 2;
    zxn_attr_ctx_free(&ctx);
    return 0;
}

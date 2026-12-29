#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

int prepare_attr_palette(const rgb_t *img, const conv_cfg_t *cfg,
                                int mode_8x1, const ext_pal_t *ext,
                                pal_sel_t *sel, zxn_attr_ctx_t *ctx,
                                const char *mode_name) {
    memset(sel, 0, sizeof(*sel));
    memset(ctx, 0, sizeof(*ctx));
    if (attr_ctx_init(ctx) != 0)
        return -1;
    const char *canon = dither_canonical(cfg->dither_name);
    if (cfg->ulanext) {
        int ink_arg = cfg->ink_colors > 0 ? (int)cfg->ink_colors : -1;
        int pap_arg = cfg->ink_colors > 0 ? -1 :
                      (cfg->pap_colors > 0 ? (int)cfg->pap_colors : -1);
        uint8_t mask = 0;
        if (resolve_ulanext_mask(ink_arg, pap_arg, &mask) != 0)
            return -1;
        int n_ink = 0, n_paper = 0;
        if (ulanext_tier(mask, &n_ink, &n_paper) != 0)
            return -1;
        sel->ink_n = n_ink;
        sel->paper_n = n_paper;
        if (get_verbose() >= 1)
            fprintf(stderr, "%s: ULANext mask=0x%02X, %d ink colours, %d paper colours\n",
                    g_prog, mask, n_ink, n_paper);
        if (ext->n > 0) {
            if (get_verbose() >= 1)
                fprintf(stderr, "%s: ULANext palette: external palette, %d colours\n",
                        g_prog, ext->n);
            if (mask == 0xFF) {
                int nb = ext->n < 256 ? ext->n : 256;
                for (int i = 0; i < 256; i++)
                    sel->ink[i] = quantize_9bit(ext->pal[i % nb]);
                sel->paper[0] = quantize_8bit(ext->n > 256 ?
                                                  ext->pal[256] : ext->pal[0]);
            } else {
                int ib = ext->n < n_ink ? ext->n : n_ink;
                for (int i = 0; i < n_ink; i++)
                    sel->ink[i] = quantize_9bit(ext->pal[i % ib]);
                int off = ext->n > n_ink ? n_ink : 0;
                int pb = ext->n - off;
                if (pb > n_paper)
                    pb = n_paper;
                if (pb < 1) {
                    off = 0;
                    pb = ext->n < n_paper ? ext->n : n_paper;
                }
                for (int j = 0; j < n_paper; j++)
                    sel->paper[j] = quantize_9bit(ext->pal[off + (j % pb)]);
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
            if (get_verbose() >= 1)
                fprintf(stderr, "%s: ULANext palette method: %s\n", g_prog,
                        zxn_palette_resolve_method(&popt) ?
                        zxn_palette_resolve_method(&popt) : "?");
            zxn_palette_result_t res;
            memset(&res, 0, sizeof(res));
            if (zxn_choose_palette(img, &popt, &res) != 0)
                return -1;
            if (get_verbose() >= 1 && res.note[0])
                fprintf(stderr, "%s: palette note: %s\n", g_prog, res.note);
            int in = res.ink_bank.l < n_ink ? res.ink_bank.l : n_ink;
            int pn = res.paper_bank.l < n_paper ? res.paper_bank.l : n_paper;
            if (in < 1)
                in = 1;
            if (pn < 1)
                pn = 1;
            for (int i = 0; i < n_ink; i++)
                sel->ink[i] = res.ink_bank.dat[i % in];
            for (int j = 0; j < n_paper; j++)
                sel->paper[j] = res.paper_bank.dat[j % pn];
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
        if (build_ulanext(mask, sel->ink, sel->ink_n,
                                        sel->paper, sel->paper_n,
                                        cfg->x9bit ? 9 : 8, sel->ext,
                                        &sel->ext_len) != 0)
            return -1;
        ctx->ulanext = 1;
        ctx->mask = mask;
        ctx->ink_bank.dat = sel->ink;
        ctx->ink_bank.l = sel->ink_n;
        ctx->paper_bank.dat = sel->paper;
        ctx->paper_bank.l = sel->paper_n;
    } else if (cfg->ulaplus) {
        int base = 64;
        if (get_verbose() >= 1)
            fprintf(stderr, "%s: ULAplus palette: %s\n", g_prog,
                    ext->n > 0 ? "external palette" : "generated");
        if (ext->n > 0) {
            for (int i = 0; i < 64; i++)
                sel->pal[i] = quantize_8bit(ext->pal[i % ext->n]);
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
            if (get_verbose() >= 1)
                fprintf(stderr, "%s: ULAplus palette method: %s\n", g_prog,
                        zxn_palette_resolve_method(&popt) ?
                        zxn_palette_resolve_method(&popt) : "?");
            zxn_palette_result_t res;
            memset(&res, 0, sizeof(res));
            if (zxn_choose_palette(img, &popt, &res) != 0)
                return -1;
            if (get_verbose() >= 1 && res.note[0])
                fprintf(stderr, "%s: palette note: %s\n", g_prog, res.note);
            int rn = res.palette.l;
            if (rn < 1)
                rn = 1;
            for (int i = 0; i < base; i++)
                sel->pal[i] = quantize_8bit(res.palette.dat[i % rn]);
            zxn_palette_result_free(&res);
        }
        sel->n = base;
        ctx->ulaplus_palette_64 = new_pal(64);
        if (!ctx->ulaplus_palette_64.dat)
            return -1;
        ctx->ulaplus = 1;
        memcpy(ctx->ulaplus_palette_64.dat, sel->pal, sizeof(rgba_t) * 64);
        if (build_ulaplus(sel->pal, sel->ext) != 0)
            return -1;
        sel->ext_len = 64;
    } else {
        if (ext->n > 0) {
            for (int i = 0; i < 16; i++)
                sel->pal[i] = i < ext->n ? quantize_9bit(ext->pal[i])
                                         : (rgba_t){.p = {0, 0, 0, 255}};
        } else {
            classic_16_palette(sel->pal, (rgba_t){.p = {0, 0, 0, 255}});
        }
        sel->n = 16;
        memcpy(ctx->palette_16.dat, sel->pal, sizeof(rgba_t) * 16);
    }
    (void)mode_8x1;
    return 0;
}

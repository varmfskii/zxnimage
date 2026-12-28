#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int zxn_choose_banks_impl(const rgb_t *img, const zxn_palette_options_t *opt,
                          const char *method, zxn_palette_result_t *out)
{
    int n_ink, n_pap;
    if (img->x != 256 || img->y != 192)
        return -1;
    uint8_t mask = (uint8_t)opt->ulanext_mask;
    zxn_ulanext_tier(mask, &n_ink, &n_pap);
    int mode_8x1 = zxn_mode_8x1(opt->mode);
    const char *d = zxn_dither_canonical(opt->dither);
    int dither = strcmp(d, "none") != 0;
    rgba_t ink[ZXN_MAX_ULA_ENTRIES], pap[128];
    memset(ink, 0, sizeof(ink));
    memset(pap, 0, sizeof(pap));
    double cost = 0.0;
    int has_cost = 0;
    int rc = 0;

    if (strcmp(method, "legacy") == 0) {
        rgb_t helper;
        int ncell = mode_8x1 ? 192 * 32 : 24 * 32;
        zxn_pair_t *pairs = malloc((size_t)ncell * sizeof(*pairs));
        if (!pairs) return -1;
        if (build_helper_9bit(img, &helper) != 0) { free(pairs); return -1; }
        if (zxn_find_unconstrained_best_pairs(&helper, mode_8x1, pairs) != 0) {
            zxn_image_free(&helper); free(pairs); return -1;
        }
        legacy_banks(&helper, pairs, ncell, mask, ink, &n_ink, pap, &n_pap);
        zxn_image_free(&helper);
        free(pairs);
        if (opt->bits == 8) {
            for (int i = 0; i < n_ink; i++) ink[i] = zxn_quantize_8bit(ink[i]);
            for (int i = 0; i < n_pap; i++) pap[i] = zxn_quantize_8bit(pap[i]);
        }
    } else if (strcmp(method, "pair") == 0) {
        rc = select_ulanext_banks_pairs(img, mode_8x1, mask, opt->bits, opt->metric, dither,
                                        opt->beta, opt->seed, opt->bank_weight_power,
                                        opt->bank_min_share, ink, pap, &cost);
        has_cost = 1;
    } else if (strcmp(method, "pixel") == 0) {
        rc = select_ulanext_banks_full(img, mode_8x1, mask, opt->bits, opt->metric, dither,
                                       opt->beta, opt->pixel_iters, opt->seed, ink, pap, &cost);
        has_cost = 1;
    } else if (strcmp(method, "independent") == 0) {
        rc = select_ulanext_banks_full(img, mode_8x1, mask, opt->bits, opt->metric, dither,
                                       opt->beta, 0, opt->seed, ink, pap, &cost);
        has_cost = 1;
    } else if (strcmp(method, "paper") == 0) {
        rc = select_ff_banks(img, mode_8x1, opt->bits, opt->metric, dither, opt->beta,
                             opt->paper_shortlist, opt->exhaustive_paper, opt->seed,
                             ink, pap, &cost);
        has_cost = 1;
    } else {
        return -1;
    }
    if (rc != 0)
        return rc;

    out->ink_bank = new_pal(n_ink);
    out->paper_bank = new_pal(n_pap);
    if (!out->ink_bank.dat || !out->paper_bank.dat) {
        zxn_palette_result_free(out);
        return -1;
    }
    memcpy(out->ink_bank.dat, ink, sizeof(rgba_t) * (size_t)n_ink);
    memcpy(out->paper_bank.dat, pap, sizeof(rgba_t) * (size_t)n_pap);
    if (has_cost) {
        out->cost = cost;
        out->has_cost = 1;
    }
    if (opt->assign) {
        int rows = mode_8x1 ? 192 : 24;
        out->attributes = malloc((size_t)rows * 32);
        if (!out->attributes) {
            zxn_palette_result_free(out);
            return -1;
        }
        out->attr_rows = rows;
        out->attr_cols = 32;
        if (assign_attributes_impl(img, mode_8x1, mask, ink, n_ink, pap, n_pap,
                                   opt->bits, opt->metric, opt->beta, dither,
                                   out->attributes) != 0) {
            zxn_palette_result_free(out);
            return -1;
        }
    }
    return 0;
}

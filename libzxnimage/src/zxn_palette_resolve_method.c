#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *zxn_palette_resolve_method(const zxn_palette_options_t *opt)
{
    const char *d;
    if (!opt)
        return NULL;
    if (opt->bits != 8 && opt->bits != 9)
        return NULL;
    if (!zxn_metric_valid(opt->metric))
        return NULL;
    if (!isfinite(opt->beta) || !isfinite(opt->weight_power) ||
        !isfinite(opt->bank_weight_power) || !isfinite(opt->bank_min_share))
        return NULL;
    d = zxn_dither_canonical(opt->dither);
    if (!d)
        return NULL;
    if (opt->bank_weight_power <= 0.0)
        return NULL;
    if (opt->bank_min_share < 0.0 || opt->bank_min_share > 0.5)
        return NULL;
    if (opt->ulanext_mask < 0 || opt->ulanext_mask > 0xFF)
        return NULL;
    if (opt->ulanext_mask == 0) {
        if (opt->size < 2 || opt->size > 256)
            return NULL;
        if (!method_valid_simple(opt->method))
            return NULL;
        if (opt->method != ZXN_METHOD_AUTO)
            return method_name(opt->method);
        if (opt->size >= zxn_grid_size(opt->bits))
            return "grid";
        return zxn_dither_classify(d) == 2 ? "cube" : "kmeans";
    } else {
        int n_ink, n_pap;
        if (zxn_ulanext_tier((uint8_t)opt->ulanext_mask, &n_ink, &n_pap) != 0)
            return NULL;
        if (!zxn_mode_valid(opt->mode))
            return NULL;
        if (!method_valid_banks(opt->method))
            return NULL;
        if (opt->method == ZXN_METHOD_PAPER && opt->ulanext_mask != 0xFF)
            return NULL;
        if (opt->method != ZXN_METHOD_AUTO)
            return method_name(opt->method);
        return opt->ulanext_mask == 0xFF ? "paper" : "pair";
    }
}

#include "zxn_internal.h"
#include <math.h>
#include <string.h>

const char *zxn_palette_resolve_method(const zxn_palette_options_t *opt)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "zxn_palette_resolve_method(opt=%p)\n",
                (const void *)opt);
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
    d = dither_canonical(opt->dither);
    if (!d)
        return NULL;
    if (opt->bank_weight_power <= 0.0)
        return NULL;
    if (opt->bank_min_share < 0.0 || opt->bank_min_share > 0.5)
        return NULL;
    if (opt->ulanext_mask < 0 || opt->ulanext_mask > 0xFF)
        return NULL;
    if (opt->ulanext_mask == 0) {
        retro_palette_options_t ropt;
        memset(&ropt, 0, sizeof(ropt));
        ropt.size = opt->size;
        ropt.bits = opt->bits;
        ropt.dither = d;
        ropt.method = (retro_method_t)opt->method;
        ropt.metric = (retro_metric_t)opt->metric;
        ropt.weight_power = opt->weight_power;
        ropt.seed = opt->seed;
        return palette_resolve_method(&ropt);
    } else {
        int n_ink, n_pap;
        if (ulanext_tier((uint8_t)opt->ulanext_mask, &n_ink, &n_pap) != 0)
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

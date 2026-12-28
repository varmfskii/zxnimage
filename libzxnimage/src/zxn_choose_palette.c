#include "zxn_internal.h"
#include <stdio.h>
#include <string.h>

int zxn_choose_palette(const rgb_t *img, const zxn_palette_options_t *opt_in,
                       zxn_palette_result_t *out)
{
    zxn_palette_options_t defopt;
    const zxn_palette_options_t *opt = opt_in;
    const char *method;
    if (!out)
        return -1;
    memset(out, 0, sizeof(*out));
    if (!opt) {
        zxn_palette_options_default(&defopt);
        opt = &defopt;
    }
    if (!img || !img->dat || img->x <= 0 || img->y <= 0)
        return -1;
    method = zxn_palette_resolve_method(opt);
    if (!method)
        return -1;
    snprintf(out->method, sizeof(out->method), "%s", method);

    if (opt->ulanext_mask == 0) {
        retro_palette_options_t ropt;
        retro_palette_result_t rres;
        memset(&ropt, 0, sizeof(ropt));
        ropt.size = opt->size;
        ropt.bits = opt->bits;
        ropt.dither = opt->dither;
        ropt.method = (retro_method_t)opt->method;
        ropt.metric = (retro_metric_t)opt->metric;
        ropt.weight_power = opt->weight_power;
        ropt.seed = opt->seed;
        if (retro_choose_palette(img, &ropt, &rres) != 0)
            return -1;
        snprintf(out->method, sizeof(out->method), "%s", rres.method);
        out->palette = rres.palette;
        rres.palette.dat = NULL;
        rres.palette.l = 0;
        snprintf(out->note, sizeof(out->note), "%s", rres.note);
        retro_palette_result_free(&rres);
        return 0;
    }
    return zxn_choose_banks_impl(img, opt, method, out);
}

#include "zxn_internal.h"
#include <stdio.h>
#include <string.h>

int zxn_choose_palette(const rgb_t *img, const zxn_palette_options_t *opt_in,
                       zxn_palette_result_t *out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "zxn_choose_palette(img=%p, opt_in=%p, out=%p)\n",
                (const void *)img,
                (const void *)opt_in,
                (const void *)out);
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
    if (get_verbose() >= 1)
        fprintf(stderr, "zxn_choose_palette: method=%s, %s, size=%d, bits=%d, dither=%s\n",
                method, opt->ulanext_mask ? "ULANext banks" : "simple palette",
                opt->size, opt->bits, opt->dither ? opt->dither : "(null)");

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
        if (choose_palette(img, &ropt, &rres) != 0)
            return -1;
        snprintf(out->method, sizeof(out->method), "%s", rres.method);
        out->palette = rres.palette;
        rres.palette.dat = NULL;
        rres.palette.l = 0;
        snprintf(out->note, sizeof(out->note), "%s", rres.note);
        palette_result_free(&rres);
        if (get_verbose() >= 1 && out->note[0])
            fprintf(stderr, "zxn_choose_palette: note: %s\n", out->note);
        return 0;
    }
    int rc = zxn_choose_banks_impl(img, opt, method, out);
    if (rc == 0 && get_verbose() >= 1) {
        fprintf(stderr, "zxn_choose_palette: %s, ink=%d, paper=%d\n",
                out->method, out->ink_bank.l, out->paper_bank.l);
        if (out->note[0])
            fprintf(stderr, "zxn_choose_palette: note: %s\n", out->note);
    }
    return rc;
}

#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void zxn_palette_options_default(zxn_palette_options_t *opt)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "zxn_palette_options_default(opt=%p)\n",
                (const void *)opt);
    if (!opt) return;
    memset(opt, 0, sizeof(*opt));
    opt->size = 16;
    opt->ulanext_mask = 0;
    opt->mode = "scr";
    opt->bits = 9;
    opt->dither = "bayer";
    opt->method = ZXN_METHOD_AUTO;
    opt->metric = ZXN_METRIC_OKLAB;
    opt->beta = 0.25;
    opt->weight_power = 0.0;
    opt->seed = 0;
    opt->pixel_iters = 6;
    opt->exhaustive_paper = 1;
    opt->paper_shortlist = 16;
    opt->assign = 1;
    opt->bank_weight_power = 1.0;
    opt->bank_min_share = 0.0;
}

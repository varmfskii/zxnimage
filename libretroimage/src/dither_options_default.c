#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void dither_options_default(retro_dither_options_t *opt)
{
    if (get_verbose() > 1)
        fprintf(stderr, "dither_options_default(opt=%p)\n", (const void *)opt);
    if (!opt) return;
    memset(opt, 0, sizeof(*opt));
    snprintf(opt->algorithm, sizeof(opt->algorithm), "floyd-steinberg");
    opt->linear = 1;
    opt->serpentine = 1;
    opt->strength = 1.0;
    opt->error_clamp = 0.3;
    opt->pair_beta = 0.25;
    opt->pair_candidates = 12;
    opt->seed = 0;
}

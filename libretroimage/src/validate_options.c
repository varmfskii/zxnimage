#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int validate_options(const retro_dither_options_t *opt)
{
    const char *c;
    if (!opt) return 0;
    if (!isfinite(opt->strength) || opt->strength < 0.0 || opt->strength > 2.0) return 0;
    if (!isfinite(opt->error_clamp) || opt->error_clamp <= 0.0) return 0;
    if (!isfinite(opt->pair_beta) || opt->pair_beta < 0.0 || opt->pair_candidates < 2) return 0;
    c = retro_dither_canonical(opt->algorithm);
    if (!c) return 0;
    if (strcmp(c, "bayer") == 0) c = "bayer8";
    return strcmp(c, opt->algorithm) == 0;
}

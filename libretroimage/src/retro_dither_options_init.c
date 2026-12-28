#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int retro_dither_options_init(retro_dither_options_t *opt, const char *algorithm)
{
    const char *canon;
    if (!opt) return -1;
    retro_dither_options_default(opt);
    canon = retro_dither_canonical(algorithm);
    if (!canon) return -1;
    if (strcmp(canon, "bayer") == 0)
        canon = "bayer8";
    snprintf(opt->algorithm, sizeof(opt->algorithm), "%s", canon);
    return 0;
}

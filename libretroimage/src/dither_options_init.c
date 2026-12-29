#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int dither_options_init(retro_dither_options_t *opt, const char *algorithm)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "dither_options_init(opt=%p, algorithm=%s)\n",
                (const void *)opt,
                algorithm ? algorithm : "(null)");
    const char *canon;
    if (!opt) return -1;
    dither_options_default(opt);
    canon = dither_canonical(algorithm);
    if (!canon) return -1;
    if (strcmp(canon, "bayer") == 0)
        canon = "bayer8";
    snprintf(opt->algorithm, sizeof(opt->algorithm), "%s", canon);
    return 0;
}

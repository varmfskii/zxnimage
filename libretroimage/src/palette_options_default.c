#include "retro_internal.h"
#include <string.h>

void palette_options_default(retro_palette_options_t *opt)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "palette_options_default(opt=%p)\n",
                (const void *)opt);
    if (!opt)
        return;
    memset(opt, 0, sizeof(*opt));
    opt->size = 16;
    opt->bits = 9;
    opt->dither = "bayer";
    opt->method = RETRO_METHOD_AUTO;
    opt->metric = RETRO_METRIC_OKLAB;
    opt->weight_power = 0.0;
    opt->seed = 0;
}

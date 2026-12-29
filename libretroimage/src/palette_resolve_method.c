#include "retro_internal.h"
#include <math.h>

static const char *retro_method_name(retro_method_t m)
{
    switch (m) {
    case RETRO_METHOD_KMEANS: return "kmeans";
    case RETRO_METHOD_CUBE: return "cube";
    case RETRO_METHOD_GRID: return "grid";
    default: return NULL;
    }
}

static int retro_method_valid_simple(retro_method_t m)
{
    return m == RETRO_METHOD_AUTO || m == RETRO_METHOD_KMEANS ||
           m == RETRO_METHOD_CUBE || m == RETRO_METHOD_GRID;
}

const char *palette_resolve_method(const retro_palette_options_t *opt)
{
    if (get_verbose() > 1)
        fprintf(stderr, "palette_resolve_method(opt=%p)\n", (const void *)opt);
    const char *d;
    if (!opt)
        return NULL;
    if (opt->bits != 8 && opt->bits != 9)
        return NULL;
    if (!zxn_metric_valid(opt->metric))
        return NULL;
    if (!isfinite(opt->weight_power))
        return NULL;
    d = dither_canonical(opt->dither);
    if (!d)
        return NULL;
    if (opt->size < 2 || opt->size > 256)
        return NULL;
    if (!retro_method_valid_simple(opt->method))
        return NULL;
    if (opt->method != RETRO_METHOD_AUTO)
        return retro_method_name(opt->method);
    if (opt->size >= zxn_grid_size(opt->bits))
        return "grid";
    return dither_classify(d) == 2 ? "cube" : "kmeans";
}

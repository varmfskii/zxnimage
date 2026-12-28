#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int pick_palette(void *ctx, size_t idx, const double v[3], double chosen[3])
{
    const pick_palette_ctx_t *pc = ctx;
    int bi = nearest_in_space(v, pc->pal_space, pc->n);
    const double *p = pc->pal_space + (size_t)bi * 3;
    (void)idx;
    chosen[0] = p[0];
    chosen[1] = p[1];
    chosen[2] = p[2];
    return bi;
}

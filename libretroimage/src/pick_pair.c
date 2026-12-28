#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int pick_pair(void *ctx, size_t idx, const double v[3], double chosen[3])
{
    const pick_pair_ctx_t *pc = ctx;
    const double *ci = pc->ink_space + idx * 3;
    const double *cp = pc->paper_space + idx * 3;
    int use_ink = sqd3(v, ci) < sqd3(v, cp);
    const double *chosenp = use_ink ? ci : cp;
    chosen[0] = chosenp[0];
    chosen[1] = chosenp[1];
    chosen[2] = chosenp[2];
    return use_ink;
}

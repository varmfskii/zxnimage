#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void legacy_extend_unique(zxn_rgb_t *target, int *tn, int limit,
                                 const zxn_rgb_t *cand, int ncand)
{
    for (int i = 0; i < ncand && *tn < limit; i++) {
        zxn_rgb_t q = zxn_quantize_9bit(cand[i]);
        int dup = 0;
        for (int j = 0; j < *tn; j++)
            if (target[j].r == q.r && target[j].g == q.g && target[j].b == q.b) { dup = 1; break; }
        if (!dup) target[(*tn)++] = q;
    }
}

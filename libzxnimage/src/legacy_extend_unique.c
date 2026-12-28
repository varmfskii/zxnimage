#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void legacy_extend_unique(rgba_t *target, int *tn, int limit,
                                 const rgba_t *cand, int ncand)
{
    for (int i = 0; i < ncand && *tn < limit; i++) {
        rgba_t q = zxn_quantize_9bit(cand[i]);
        int dup = 0;
        for (int j = 0; j < *tn; j++)
            if (target[j].p[R] == q.p[R] && target[j].p[G] == q.p[G] && target[j].p[B] == q.p[B]) { dup = 1; break; }
        if (!dup) target[(*tn)++] = q;
    }
}

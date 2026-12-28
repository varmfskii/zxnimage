#include "retro_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int zxn_rng_weighted(zxn_rng_t *rng, const double *w, int n)
{
    double total = 0.0, r, acc = 0.0;
    int last = 0;
    for (int i = 0; i < n; i++) {
        if (w[i] > 0.0) {
            total += w[i];
            last = i;
        }
    }
    if (total <= 0.0)
        return n > 0 ? 0 : -1;
    r = zxn_rng_double(rng) * total;
    for (int i = 0; i < n; i++) {
        if (w[i] <= 0.0)
            continue;
        acc += w[i];
        if (acc >= r)
            return i;
    }
    return last;
}

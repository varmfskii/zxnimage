#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int nearest_in_space(const double v[3], const double *pal_space, int u)
{
    int best = 0;
    double bd = sqd3(v, pal_space);
    for (int i = 1; i < u; i++) {
        const double *p = pal_space + (size_t)i * 3;
        double dr = v[0] - p[0];
        double dg = v[1] - p[1];
        double db = v[2] - p[2];
        double d = dr * dr + dg * dg + db * db;
        if (d < bd) { bd = d; best = i; if (d == 0.0) break; }
    }
    return best;
}

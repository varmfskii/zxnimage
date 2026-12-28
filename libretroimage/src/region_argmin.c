#include "retro_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int region_argmin(const double *row, int n)
{
    int best = 0;
    double bd = row[0];
    for (int i = 1; i < n; i++) {
        if (row[i] < bd) {
            bd = row[i];
            best = i;
        }
    }
    return best;
}

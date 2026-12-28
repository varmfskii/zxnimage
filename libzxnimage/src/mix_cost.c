#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

double mix_cost(double pa, double pb, double ab, double beta, int dither)
{
    if (!dither)
        return pa < pb ? pa : pb;
    double dot = (pa + ab - pb) * 0.5;
    double t = 0.0;
    if (ab > 0.0) {
        t = dot / ab;
        if (t < 0.0) t = 0.0;
        else if (t > 1.0) t = 1.0;
    }
    double d2 = pa - 2.0 * t * dot + t * t * ab;
    if (beta != 0.0)
        d2 += beta * t * (1.0 - t) * ab;
    return d2;
}

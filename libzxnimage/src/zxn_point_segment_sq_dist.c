#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

double zxn_point_segment_sq_dist(zxn_rgb_t p, zxn_rgb_t a, zxn_rgb_t b)
{
    double abx = (double)b.r - a.r;
    double aby = (double)b.g - a.g;
    double abz = (double)b.b - a.b;
    double ab_len_sq = abx * abx + aby * aby + abz * abz;
    double apx = (double)p.r - a.r;
    double apy = (double)p.g - a.g;
    double apz = (double)p.b - a.b;
    if (ab_len_sq == 0.0)
        return apx * apx + apy * apy + apz * apz;
    double t = (apx * abx + apy * aby + apz * abz) / ab_len_sq;
    if (t < 0.0) t = 0.0;
    else if (t > 1.0) t = 1.0;
    double dx = apx - t * abx;
    double dy = apy - t * aby;
    double dz = apz - t * abz;
    return dx * dx + dy * dy + dz * dz;
}

#include "retro_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

double zxn_point_segment_sq_dist(rgba_t p, rgba_t a, rgba_t b)
{
    double abx = (double)b.p[R] - a.p[R];
    double aby = (double)b.p[G] - a.p[G];
    double abz = (double)b.p[B] - a.p[B];
    double ab_len_sq = abx * abx + aby * aby + abz * abz;
    double apx = (double)p.p[R] - a.p[R];
    double apy = (double)p.p[G] - a.p[G];
    double apz = (double)p.p[B] - a.p[B];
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

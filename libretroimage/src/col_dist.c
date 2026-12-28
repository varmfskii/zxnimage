#include "retro_internal.h"

int col_dist(rgba_t a, rgba_t b)
{
    int f, d;
    f = (int)a.p[R] - (int)b.p[R];
    d = f * f;
    f = (int)a.p[G] - (int)b.p[G];
    d += f * f;
    f = (int)a.p[B] - (int)b.p[B];
    d += f * f;
    return d;
}

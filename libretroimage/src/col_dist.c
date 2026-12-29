#include "retro_internal.h"

int col_dist(rgba_t a, rgba_t b)
{
    if (get_verbose() > 1)
        fprintf(stderr, "col_dist(a=0x%08x, b=0x%08x)\n", a.rgba, b.rgba);
    int f, d;
    f = (int)a.p[R] - (int)b.p[R];
    d = f * f;
    f = (int)a.p[G] - (int)b.p[G];
    d += f * f;
    f = (int)a.p[B] - (int)b.p[B];
    d += f * f;
    return d;
}

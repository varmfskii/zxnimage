#include "retro_internal.h"

int col_distg(uint8_t a, rgba_t b)
{
    if (get_verbose() > 1)
        fprintf(stderr, "col_distg(a=%u, b=0x%08x)\n", (unsigned)a, b.rgba);
    int f, d;
    f = (int)a - (int)b.p[R];
    d = 900 * f * f;
    f = (int)a - (int)b.p[G];
    d += 3481 * f * f;
    f = (int)a - (int)b.p[B];
    d += 121 * f * f;
    return d;
}

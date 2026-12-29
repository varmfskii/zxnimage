#include "retro_internal.h"

int palix(rgba_t color, pal_t pal)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "palix(color=0x%08x, pal=pal(%d))\n",
                color.rgba,
                pal.l);
    int i, ix;
    unsigned int min, dist;
    min = (unsigned int)col_dist(color, pal.dat[0]);
    ix = 0;
    for (i = 1; i < pal.l; i++) {
        dist = (unsigned int)col_dist(color, pal.dat[i]);
        if (dist < min) {
            min = dist;
            ix = i;
        }
    }
    return ix;
}

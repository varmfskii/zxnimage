#include "retro_internal.h"

int palix(rgba_t color, pal_t pal)
{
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

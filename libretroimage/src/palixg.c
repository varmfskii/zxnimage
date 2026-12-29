#include "retro_internal.h"

int palixg(uint8_t gray, pal_t pal)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "palixg(gray=%u, pal=pal(%d))\n",
                (unsigned)gray,
                pal.l);
    int i, ix;
    unsigned int min, dist;
    min = (unsigned int)col_distg(gray, pal.dat[0]);
    ix = 0;
    for (i = 1; i < pal.l; i++) {
        dist = (unsigned int)col_distg(gray, pal.dat[i]);
        if (dist < min) {
            min = dist;
            ix = i;
        }
    }
    return ix;
}

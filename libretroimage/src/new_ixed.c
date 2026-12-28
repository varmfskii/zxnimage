#include "retro_internal.h"
#include <stdlib.h>

ixed_t new_ixed(int x, int y, int d)
{
    ixed_t rv;
    int i;
    if (get_verbose() > 1)
        fprintf(stderr, "new_ixed(%d, %d, %d)\n", x, y, d);
    rv.x = x;
    rv.y = y;
    rv.dat = (uint8_t **)malloc((size_t)y * sizeof(uint8_t *) +
                                (size_t)x * (size_t)y * sizeof(uint8_t));
    if (rv.dat) {
        rv.dat[0] = (uint8_t *)(rv.dat + y);
        for (i = 1; i < y; i++)
            rv.dat[i] = rv.dat[0] + (size_t)rv.x * (size_t)i;
    }
    rv.pal = new_pal(d);
    return rv;
}

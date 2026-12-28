#include "retro_internal.h"
#include <stdlib.h>

bm_t new_bm(int x, int y)
{
    bm_t rv;
    int i;
    if (get_verbose() > 1)
        fprintf(stderr, "new_bm(%d, %d)\n", x, y);
    rv.x = x;
    rv.y = y;
    rv.dat = (uint8_t **)malloc((size_t)y *
                                (sizeof(uint8_t *) + (size_t)(7 + x) / 8));
    if (!rv.dat)
        return rv;
    rv.dat[0] = (uint8_t *)(rv.dat + y);
    for (i = 1; i < y; i++)
        rv.dat[i] = rv.dat[0] + (size_t)(7 + rv.x) / 8 * (size_t)i;
    return rv;
}

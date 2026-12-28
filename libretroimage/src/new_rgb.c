#include "retro_internal.h"
#include <stdlib.h>

rgb_t new_rgb(int x, int y, int gray)
{
    rgb_t rv;
    int i;
    if (get_verbose() > 1)
        fprintf(stderr, "new_rgb(%d, %d, %d)\n", x, y, gray);
    rv.x = x;
    rv.y = y;
    rv.gray = gray;
    if (gray) {
        rv.gdat = (uint8_t **)malloc((size_t)y * sizeof(uint8_t *) +
                                     (size_t)x * (size_t)y * sizeof(uint8_t));
        if (!rv.gdat)
            return rv;
        rv.gdat[0] = (uint8_t *)(rv.gdat + y);
        for (i = 1; i < y; i++)
            rv.gdat[i] = rv.gdat[0] + (size_t)rv.x * (size_t)i;
    } else {
        rv.dat = (rgba_t **)malloc((size_t)y * sizeof(rgba_t *) +
                                   (size_t)x * (size_t)y * sizeof(rgba_t));
        if (!rv.dat)
            return rv;
        rv.dat[0] = (rgba_t *)(rv.dat + y);
        for (i = 1; i < y; i++)
            rv.dat[i] = rv.dat[0] + (size_t)rv.x * (size_t)i;
    }
    return rv;
}

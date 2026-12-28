#include "retro_internal.h"
#include <stdlib.h>

pal_t new_pal(int d)
{
    pal_t rv;
    if (get_verbose() > 1)
        fprintf(stderr, "new_pal(%d)\n", d);
    if (d <= 0) {
        rv.dat = NULL;
        rv.l = 0;
        return rv;
    }
    rv.l = d;
    rv.dat = (rgba_t *)malloc((size_t)d * sizeof(rgba_t));
    return rv;
}

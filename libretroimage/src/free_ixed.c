#include "retro_internal.h"
#include <stdlib.h>

void free_ixed(ixed_t i)
{
    if (get_verbose() > 1)
        fprintf(stderr, "free_ixed(ixed_t: %dx%d)\n", i.x, i.y);
    if (i.dat) {
        free(i.dat);
        i.dat = NULL;
    }
    i.x = 0;
    i.y = 0;
    free_pal(i.pal);
}

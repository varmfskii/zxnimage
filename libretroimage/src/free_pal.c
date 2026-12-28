#include "retro_internal.h"
#include <stdlib.h>

void free_pal(pal_t p)
{
    if (get_verbose() > 1)
        fprintf(stderr, "free_pal(pal_t: %d)\n", p.l);
    if (p.dat) {
        free(p.dat);
        p.dat = NULL;
    }
    p.l = 0;
}

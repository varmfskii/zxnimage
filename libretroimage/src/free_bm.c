#include "retro_internal.h"
#include <stdlib.h>

void free_bm(bm_t r)
{
    if (get_verbose() > 1)
        fprintf(stderr, "free_bm(bm_t: %dx%d)\n", r.x, r.y);
    if (r.dat) {
        free(r.dat);
        r.dat = NULL;
    }
    r.x = 0;
    r.y = 0;
}

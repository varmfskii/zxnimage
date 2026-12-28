#include "retro_internal.h"
#include <stdlib.h>

void free_rgb(rgb_t r)
{
    if (get_verbose() > 1)
        fprintf(stderr, "free_rgb(rgb_t: %dx%d)\n", r.x, r.y);
    if (r.gray && r.gdat) {
        free(r.gdat);
        r.gdat = NULL;
    } else if (!r.gray && r.dat) {
        free(r.dat);
        r.dat = NULL;
    }
    r.x = 0;
    r.y = 0;
}

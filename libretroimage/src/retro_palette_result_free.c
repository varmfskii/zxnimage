#include "retro_internal.h"
#include <string.h>

void retro_palette_result_free(retro_palette_result_t *r)
{
    if (!r)
        return;
    free_pal(r->palette);
    memset(r, 0, sizeof(*r));
}

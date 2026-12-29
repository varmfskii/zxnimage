#include "retro_internal.h"
#include <string.h>

void palette_result_free(retro_palette_result_t *r)
{
    if (get_verbose() > 1)
        fprintf(stderr, "palette_result_free(r=%p)\n", (const void *)r);
    if (!r)
        return;
    free_pal(r->palette);
    memset(r, 0, sizeof(*r));
}

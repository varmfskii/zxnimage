#include "retro_internal.h"

void writepal(pal_t pal, FILE *out)
{
    if (get_verbose() > 1)
        fprintf(stderr, "writepal(%d, %p)\n", pal.l, (void *)out);
    fwrite(pal.dat, sizeof(rgba_t), (size_t)pal.l, out);
}

#include "retro_internal.h"
#include <stdlib.h>
#include <string.h>

pal_t readpal(int len, FILE *in)
{
    pal_t pal;
    size_t readlen;
    memset(&pal, 0, sizeof(pal));
    if (get_verbose() > 1)
        fprintf(stderr, "readpal(%d, %p)\n", len, (void *)in);
    if (len < 0 || !in)
        return pal;
    if (len == 0)
        goto done;
    pal.dat = (rgba_t *)calloc((size_t)len, sizeof(rgba_t));
    if (!pal.dat)
        return pal;
    readlen = fread(pal.dat, sizeof(rgba_t), (size_t)len, in);
    if (readlen != (size_t)len) {
        fprintf(stderr, "palette file does not match length\n");
        free(pal.dat);
        pal.dat = NULL;
        pal.l = 0;
    } else {
        pal.l = len;
    }
done:
    if (get_verbose() > 1)
        fprintf(stderr, "return pal_t: %d\n", pal.l);
    return pal;
}

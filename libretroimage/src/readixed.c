#include "retro_internal.h"
#include <string.h>

ixed_t readixed(struct pam *in, pal_t pal)
{
    ixed_t out;
    rgb_t rgb;
    memset(&out, 0, sizeof(out));
    if (get_verbose() > 1)
        fprintf(stderr, "readixed(%p, pal_t: %d)\n", (void *)in, pal.l);
    rgb = readrgb(in);
    if ((rgb.gray && !rgb.gdat) || (!rgb.gray && !rgb.dat))
        return out;
    out = rgb2index(rgb, pal);
    free_rgb(rgb);
    if (get_verbose() > 1)
        fprintf(stderr, "return ixed_t: %dx%d\n", out.x, out.y);
    return out;
}

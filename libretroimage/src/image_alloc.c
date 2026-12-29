#include "retro_internal.h"
#include <string.h>

rgb_t image_alloc(int w, int h)
{
    if (get_verbose() > 1)
        fprintf(stderr, "image_alloc(w=%d, h=%d)\n", w, h);
    rgb_t img = {0};
    size_t total;
    if (w <= 0 || h <= 0)
        return img;
    total = (size_t)w * (size_t)h;
    if ((size_t)w != total / (size_t)h || total > SIZE_MAX / sizeof(rgba_t))
        return img;
    img = new_rgb(w, h, 0);
    if (!img.dat)
        return (rgb_t){0};
    memset(img.dat[0], 0, total * sizeof(rgba_t));
    for (size_t i = 0; i < total; i++)
        img.dat[0][i].p[A] = 255;
    return img;
}

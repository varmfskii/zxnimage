#include "retro_internal.h"

rgba_t idx9_rgb(uint16_t idx)
{
    rgba_t c;
    c.p[R] = (uint8_t)PAL3TO8((idx >> 6) & 7u);
    c.p[G] = (uint8_t)PAL3TO8((idx >> 3) & 7u);
    c.p[B] = (uint8_t)PAL3TO8(idx & 7u);
    c.p[A] = 255;
    return c;
}

int rgb_in_list(const rgba_t *list, int n, rgba_t c)
{
    for (int i = 0; i < n; i++)
        if (list[i].p[R] == c.p[R] && list[i].p[G] == c.p[G] && list[i].p[B] == c.p[B])
            return 1;
    return 0;
}

void pad_palette(rgba_t *pal, int *pn, int size, char *note)
{
    if (*pn < size) {
        if (note)
            snprintf(note, 160, "image supports only %d distinct colours; padded to %d with black",
                     *pn, size);
        while (*pn < size)
            pal[(*pn)++] = (rgba_t){.p = {0, 0, 0, 255}};
    }
}

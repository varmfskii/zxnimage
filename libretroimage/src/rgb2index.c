#include "retro_internal.h"
#include <string.h>

ixed_t rgb2index(rgb_t rgb, pal_t pal)
{
    ixed_t ixed;
    int r, c;
    if (get_verbose() > 1)
        fprintf(stderr, "rgb2index(rgb_t: %dx%d, pal_t: %d)\n",
                rgb.x, rgb.y, pal.l);
    ixed = new_ixed(rgb.x, rgb.y, pal.l);
    if (!ixed.dat || (pal.l > 0 && !ixed.pal.dat)) {
        free_ixed(ixed);
        memset(&ixed, 0, sizeof(ixed));
        return ixed;
    }
    if (pal.l > 0 && pal.dat)
        memcpy(ixed.pal.dat, pal.dat, (size_t)pal.l * sizeof(rgba_t));
    if (rgb.gray) {
        for (r = 0; r < ixed.y; r++) {
            for (c = 0; c < ixed.x; c++) {
                ixed.dat[r][c] = pal.l > 0 ?
                    (uint8_t)((pal.l - 1) * rgb.gdat[r][c] / 255) : 0;
            }
        }
    } else {
        for (r = 0; r < ixed.y; r++) {
            for (c = 0; c < ixed.x; c++) {
                ixed.dat[r][c] = (uint8_t)palix(rgb.dat[r][c], pal);
            }
        }
    }
    if (get_verbose() > 1)
        fprintf(stderr, "return ixed_t: %dx%d\n", ixed.x, ixed.y);
    return ixed;
}

#include "ppmtoscr.h"
#include <stdlib.h>

pal_t scr_palette(rgb_t img, ulactx_t ula) {
    if (ula.ulanext)
        return make_ulanext_pal(img, ula);
    if (ula.ulaplus)
        return make_ulaplus_pal(img, ula);
    return make_ula_pal(img, ula);
}

uint8_t *scr_solve_attrs(rgb_t img, pal_t pal, ulactx_t ula) {
    return solve_attrs(img, pal, ula);
}

uint8_t *scr_dither(rgb_t img, const uint8_t *attrs, pal_t pal, ulactx_t ula) {
    return dither_ixed(img, attrs, pal, ula);
}

int scr_pack(const uint8_t *bits, int w, int h, pal_t pal,
             uint8_t **scr_out, size_t *scr_len,
             uint8_t **pal_out, size_t *pal_len) {
    if (scr_out)
        *scr_out = NULL;
    if (scr_len)
        *scr_len = 0;
    if (pal_out)
        *pal_out = NULL;
    if (pal_len)
        *pal_len = 0;

    if (!bits || !scr_out || !pal_out)
        return -1;

    uint8_t *scr = pack_ula(bits, w, h, scr_len);
    if (!scr)
        return -1;

    uint8_t *pal_bytes = pack_pal(pal, pal_len);
    if (!pal_bytes) {
        free(scr);
        if (scr_len)
            *scr_len = 0;
        return -1;
    }

    *scr_out = scr;
    *pal_out = pal_bytes;
    return 0;
}

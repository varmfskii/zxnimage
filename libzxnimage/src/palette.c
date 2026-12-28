#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

int method_valid_simple(zxn_method_t m)
{
    return m == ZXN_METHOD_AUTO || m == ZXN_METHOD_LEGACY ||
           m == ZXN_METHOD_KMEANS || m == ZXN_METHOD_CUBE;
}

int method_valid_banks(zxn_method_t m)
{
    return m == ZXN_METHOD_AUTO || m == ZXN_METHOD_LEGACY ||
           m == ZXN_METHOD_PAIR || m == ZXN_METHOD_PIXEL ||
           m == ZXN_METHOD_INDEPENDENT || m == ZXN_METHOD_PAPER;
}

void zxn_palette_result_free(zxn_palette_result_t *r)
{
    if (!r)
        return;
    free_pal(r->palette);
    free_pal(r->ink_bank);
    free_pal(r->paper_bank);
    free(r->attributes);
    memset(r, 0, sizeof(*r));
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

pal_t palette(int n)
{
    int i;
    pal_t rv;
    static uint8_t v3to8[] = {0, 36, 73, 109, 146, 182, 219, 255};
    static uint8_t v2to8[] = {0, 109, 182, 255};
    static uint8_t pal1[] = {
        0, 0, 0, 255,
        255, 255, 255, 255,
    };
    static uint8_t pal2[] = {
        0, 0, 0, 255,
        255, 0, 0, 255,
        0, 255, 255, 255,
        255, 255, 255, 255,
    };
    static uint32_t pal4[] = ULACOLOURS;
    if (get_verbose() > 1)
        fprintf(stderr, "palette(%d)\n", n);
    switch (n) {
    case 1:
        rv = new_pal(2);
        if (rv.dat) memcpy(rv.dat, pal1, 2 * sizeof(rgba_t));
        return rv;
    case 2:
        rv = new_pal(4);
        if (rv.dat) memcpy(rv.dat, pal2, 4 * sizeof(rgba_t));
        return rv;
    case 4:
        rv = new_pal(16);
        if (rv.dat) memcpy(rv.dat, pal4, 16 * sizeof(rgba_t));
        return rv;
    case 8:
        rv = new_pal(256);
        if (!rv.dat) return rv;
        for (i = 0; i < 256; i++) {
            rv.dat[i].p[R] = v3to8[(i >> 5) & 7];
            rv.dat[i].p[G] = v3to8[(i >> 2) & 7];
            rv.dat[i].p[B] = v2to8[i & 3];
            rv.dat[i].p[A] = 0xff;
        }
        return rv;
    }
    rv.dat = NULL;
    rv.l = 0;
    if (get_verbose() > 1)
        fprintf(stderr, "return pal_t: %d\n", rv.l);
    return rv;
}

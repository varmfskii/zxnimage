#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

zxn_rgb_t idx9_rgb(uint16_t idx)
{
    zxn_rgb_t c;
    c.r = zxn_expand3((uint8_t)((idx >> 6) & 7u));
    c.g = zxn_expand3((uint8_t)((idx >> 3) & 7u));
    c.b = zxn_expand3((uint8_t)(idx & 7u));
    return c;
}

int rgb_in_list(const zxn_rgb_t *list, int n, zxn_rgb_t c)
{
    for (int i = 0; i < n; i++)
        if (list[i].r == c.r && list[i].g == c.g && list[i].b == c.b)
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
    if (!r) return;
    free(r->attributes);
    r->attributes = NULL;
}

void pad_palette(zxn_rgb_t *pal, int *pn, int size, char *note)
{
    if (*pn < size) {
        if (note)
            snprintf(note, 160, "image supports only %d distinct colours; padded to %d with black",
                     *pn, size);
        while (*pn < size)
            pal[(*pn)++] = (zxn_rgb_t){0, 0, 0};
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

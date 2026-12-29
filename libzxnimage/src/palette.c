#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int method_valid_simple(zxn_method_t m)
{
    return m == ZXN_METHOD_AUTO || m == ZXN_METHOD_KMEANS ||
           m == ZXN_METHOD_CUBE;
}

int method_valid_banks(zxn_method_t m)
{
    return m == ZXN_METHOD_AUTO || m == ZXN_METHOD_PAIR ||
           m == ZXN_METHOD_PIXEL || m == ZXN_METHOD_INDEPENDENT ||
           m == ZXN_METHOD_PAPER;
}

void zxn_palette_result_free(zxn_palette_result_t *r)
{
    if (get_verbose() > 1)
        fprintf(stderr, "zxn_palette_result_free(r=%p)\n", (const void *)r);
    if (!r)
        return;
    free_pal(r->palette);
    free_pal(r->ink_bank);
    free_pal(r->paper_bank);
    free(r->attributes);
    memset(r, 0, sizeof(*r));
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
    static const rgba_t pal4[16] = {
        {.p = {0, 0, 0, 255}},       {.p = {0, 0, 182, 255}},
        {.p = {182, 0, 0, 255}},     {.p = {182, 0, 182, 255}},
        {.p = {0, 182, 0, 255}},     {.p = {182, 182, 0, 255}},
        {.p = {0, 182, 182, 255}},   {.p = {182, 182, 182, 255}},
        {.p = {0, 0, 0, 255}},       {.p = {0, 0, 255, 255}},
        {.p = {255, 0, 0, 255}},     {.p = {255, 0, 255, 255}},
        {.p = {0, 255, 0, 255}},     {.p = {0, 255, 255, 255}},
        {.p = {255, 255, 0, 255}},   {.p = {255, 255, 255, 255}}
    };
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

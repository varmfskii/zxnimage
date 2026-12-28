#include "zxn_internal.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

const char *const ORDERED[] = {
    "bayer2", "bayer4", "bayer8", "bayer16", "halftone4", "bluenoise", "noise", NULL
};
const char *const LEGACY[] = {
    "none", "bayer", "floyd-steinberg", "atkinson", NULL
};

uint8_t zxn_q2(uint8_t v)
{
    uint32_t q = ((uint32_t)v * 3u + 127u) / 255u;
    return (uint8_t)(q > 3u ? 3u : q);
}

rgba_t zxn_quantize_9bit(rgba_t c)
{
    rgba_t out;
    out.p[R] = (uint8_t)PAL3TO8(PAL8TO3(c.p[R]));
    out.p[G] = (uint8_t)PAL3TO8(PAL8TO3(c.p[G]));
    out.p[B] = (uint8_t)PAL3TO8(PAL8TO3(c.p[B]));
    out.p[A] = 255;
    return out;
}

rgba_t zxn_quantize_8bit(rgba_t c)
{
    rgba_t out;
    uint8_t b2 = zxn_q2(c.p[B]);
    uint8_t b3 = (uint8_t)((b2 << 1) | (b2 >> 1));
    out.p[R] = (uint8_t)PAL3TO8(PAL8TO3(c.p[R]));
    out.p[G] = (uint8_t)PAL3TO8(PAL8TO3(c.p[G]));
    out.p[B] = (uint8_t)PAL3TO8(b3);
    out.p[A] = 255;
    return out;
}

uint8_t zxn_rgb_to_8bit_byte(rgba_t c)
{
    return (uint8_t)((PAL8TO3(c.p[R]) << 5) | (PAL8TO3(c.p[G]) << 2) |
                     zxn_q2(c.p[B]));
}

uint8_t zxn_rgb_to_ulaplus_byte(rgba_t c)
{
    return (uint8_t)((PAL8TO3(c.p[G]) << 5) | (PAL8TO3(c.p[R]) << 2) |
                     zxn_q2(c.p[B]));
}

void zxn_rgb_to_9bit_bytes(rgba_t c, uint8_t *byte0, uint8_t *byte1)
{
    uint8_t r3 = (uint8_t)PAL8TO3(c.p[R]);
    uint8_t g3 = (uint8_t)PAL8TO3(c.p[G]);
    uint8_t b3 = (uint8_t)PAL8TO3(c.p[B]);
    if (byte0)
        *byte0 = (uint8_t)(((r3 & 7u) << 5) | ((g3 & 7u) << 2) | ((b3 >> 1) & 3u));
    if (byte1)
        *byte1 = (uint8_t)(b3 & 1u);
}

int zxn_luma(rgba_t c)
{
    return c.p[R] * 299 + c.p[G] * 587 + c.p[B] * 114;
}

int in_list(const char *const *list, const char *key)
{
    for (int i = 0; list[i]; i++)
        if (strcmp(list[i], key) == 0)
            return 1;
    return 0;
}

int zxn_dither_is_legacy(const char *name)
{
    const char *c = zxn_dither_canonical(name);
    return c ? in_list(LEGACY, c) : 0;
}

int zxn_dither_classify(const char *name)
{
    const char *c = zxn_dither_canonical(name);
    if (!c) return -1;
    if (strcmp(c, "none") == 0)
        return 0;
    if (strcmp(c, "bayer") == 0 || in_list(ORDERED, c))
        return 1;
    return 2;
}

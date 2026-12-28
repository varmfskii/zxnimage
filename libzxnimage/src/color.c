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

uint8_t zxn_q3(uint8_t v)
{
    uint32_t q = ((uint32_t)v * 7u + 127u) / 255u;
    return (uint8_t)(q > 7u ? 7u : q);
}

uint8_t zxn_q2(uint8_t v)
{
    uint32_t q = ((uint32_t)v * 3u + 127u) / 255u;
    return (uint8_t)(q > 3u ? 3u : q);
}

uint8_t zxn_expand3(uint8_t q3)
{
    return (uint8_t)(((uint32_t)q3 * 255u + 3u) / 7u);
}

zxn_rgb_t zxn_quantize_9bit(zxn_rgb_t c)
{
    zxn_rgb_t out;
    out.r = zxn_expand3(zxn_q3(c.r));
    out.g = zxn_expand3(zxn_q3(c.g));
    out.b = zxn_expand3(zxn_q3(c.b));
    return out;
}

zxn_rgb_t zxn_quantize_8bit(zxn_rgb_t c)
{
    zxn_rgb_t out;
    uint8_t b2 = zxn_q2(c.b);
    uint8_t b3 = (uint8_t)((b2 << 1) | (b2 >> 1));
    out.r = zxn_expand3(zxn_q3(c.r));
    out.g = zxn_expand3(zxn_q3(c.g));
    out.b = zxn_expand3(b3);
    return out;
}

uint8_t zxn_rgb_to_8bit_byte(zxn_rgb_t c)
{
    return (uint8_t)((zxn_q3(c.r) << 5) | (zxn_q3(c.g) << 2) | zxn_q2(c.b));
}

uint8_t zxn_rgb_to_ulaplus_byte(zxn_rgb_t c)
{
    return (uint8_t)((zxn_q3(c.g) << 5) | (zxn_q3(c.r) << 2) | zxn_q2(c.b));
}

void zxn_rgb_to_9bit_bytes(zxn_rgb_t c, uint8_t *byte0, uint8_t *byte1)
{
    uint8_t r3 = zxn_q3(c.r);
    uint8_t g3 = zxn_q3(c.g);
    uint8_t b3 = zxn_q3(c.b);
    if (byte0)
        *byte0 = (uint8_t)(((r3 & 7u) << 5) | ((g3 & 7u) << 2) | ((b3 >> 1) & 3u));
    if (byte1)
        *byte1 = (uint8_t)(b3 & 1u);
}

int zxn_luma(zxn_rgb_t c)
{
    return c.r * 299 + c.g * 587 + c.b * 114;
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

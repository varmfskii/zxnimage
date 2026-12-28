#include "zxn_internal.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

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

zxn_rgb_t zxn_9bit_bytes_to_rgb(uint8_t byte0, uint8_t byte1)
{
    uint8_t r3 = (uint8_t)((byte0 >> 5) & 7u);
    uint8_t g3 = (uint8_t)((byte0 >> 2) & 7u);
    uint8_t b3 = (uint8_t)(((byte0 & 3u) << 1) | (byte1 & 1u));
    zxn_rgb_t out;
    out.r = zxn_expand3(r3);
    out.g = zxn_expand3(g3);
    out.b = zxn_expand3(b3);
    return out;
}

zxn_rgb_t zxn_8bit_byte_to_rgb(uint8_t value)
{
    uint8_t r3 = (uint8_t)((value >> 5) & 7u);
    uint8_t g3 = (uint8_t)((value >> 2) & 7u);
    uint8_t b2 = (uint8_t)(value & 3u);
    uint8_t b3 = (uint8_t)((b2 << 1) | (b2 >> 1));
    zxn_rgb_t out;
    out.r = zxn_expand3(r3);
    out.g = zxn_expand3(g3);
    out.b = zxn_expand3(b3);
    return out;
}

int zxn_luma(zxn_rgb_t c)
{
    return c.r * 299 + c.g * 587 + c.b * 114;
}

int zxn_ulanext_tier(uint8_t mask, int *n_ink, int *n_paper)
{
    switch (mask) {
    case 0x01: if (n_ink) *n_ink = 2;   if (n_paper) *n_paper = 128; return 0;
    case 0x03: if (n_ink) *n_ink = 4;   if (n_paper) *n_paper = 64;  return 0;
    case 0x07: if (n_ink) *n_ink = 8;   if (n_paper) *n_paper = 32;  return 0;
    case 0x0F: if (n_ink) *n_ink = 16;  if (n_paper) *n_paper = 16;  return 0;
    case 0x1F: if (n_ink) *n_ink = 32;  if (n_paper) *n_paper = 8;   return 0;
    case 0x3F: if (n_ink) *n_ink = 64;  if (n_paper) *n_paper = 4;   return 0;
    case 0x7F: if (n_ink) *n_ink = 128; if (n_paper) *n_paper = 2;   return 0;
    case 0xFF: if (n_ink) *n_ink = 256; if (n_paper) *n_paper = 1;   return 0;
    default: return -1;
    }
}

static int next_pow2_clamped(int value, int min_val, int max_val)
{
    int p = 1;
    if (value <= min_val)
        return min_val;
    while (p < value)
        p <<= 1;
    if (p < min_val) p = min_val;
    if (p > max_val) p = max_val;
    return p;
}

int zxn_resolve_ulanext_mask(int ink_colors, int paper_colors, uint8_t *mask)
{
    if (!mask)
        return -1;
    if (ink_colors >= 0 && paper_colors >= 0)
        return -1;
    if (ink_colors >= 0) {
        int inks;
        if (ink_colors < 1 || ink_colors > 256)
            return -1;
        inks = next_pow2_clamped(ink_colors, 2, 256);
        switch (inks) {
        case 2: *mask = 0x01; return 0;
        case 4: *mask = 0x03; return 0;
        case 8: *mask = 0x07; return 0;
        case 16: *mask = 0x0F; return 0;
        case 32: *mask = 0x1F; return 0;
        case 64: *mask = 0x3F; return 0;
        case 128: *mask = 0x7F; return 0;
        default: *mask = 0xFF; return 0;
        }
    }
    if (paper_colors >= 0) {
        int papers;
        if (paper_colors < 1 || paper_colors > 128)
            return -1;
        papers = next_pow2_clamped(paper_colors, 1, 128);
        switch (papers) {
        case 1: *mask = 0xFF; return 0;
        case 2: *mask = 0x7F; return 0;
        case 4: *mask = 0x3F; return 0;
        case 8: *mask = 0x1F; return 0;
        case 16: *mask = 0x0F; return 0;
        case 32: *mask = 0x07; return 0;
        case 64: *mask = 0x03; return 0;
        default: *mask = 0x01; return 0;
        }
    }
    *mask = 0x0F;
    return 0;
}

/* --------------------------------------------------------- dither names */

static const char *const ORDERED[] = {
    "bayer2", "bayer4", "bayer8", "bayer16", "halftone4", "bluenoise", "noise", NULL
};
static const char *const LEGACY[] = {
    "none", "bayer", "floyd-steinberg", "atkinson", NULL
};

static int in_list(const char *const *list, const char *key)
{
    for (int i = 0; list[i]; i++)
        if (strcmp(list[i], key) == 0)
            return 1;
    return 0;
}

static const char *alias_name(const char *key)
{
    if (strcmp(key, "b") == 0 || strcmp(key, "bayer") == 0) return "bayer";
    if (strcmp(key, "f") == 0 || strcmp(key, "fs") == 0 || strcmp(key, "floyd") == 0) return "floyd-steinberg";
    if (strcmp(key, "a") == 0) return "atkinson";
    if (strcmp(key, "n") == 0) return "none";
    if (strcmp(key, "jjn") == 0 || strcmp(key, "jarvis-judice-ninke") == 0) return "jarvis";
    if (strcmp(key, "sierra3") == 0) return "sierra";
    if (strcmp(key, "sierra-2") == 0) return "sierra2";
    if (strcmp(key, "sierralite") == 0) return "sierra-lite";
    if (strcmp(key, "blue") == 0 || strcmp(key, "blue-noise") == 0) return "bluenoise";
    if (strcmp(key, "white") == 0 || strcmp(key, "random") == 0) return "noise";
    if (strcmp(key, "halftone") == 0) return "halftone4";
    return NULL;
}

/* We need to return a pointer to a static canonical spelling. */
const char *zxn_dither_canonical(const char *name)
{
    static const char *names[] = {
        "none", "bayer", "floyd-steinberg", "atkinson", "bayer2", "bayer4",
        "bayer8", "bayer16", "halftone4", "bluenoise", "noise", "jarvis",
        "stucki", "burkes", "sierra", "sierra2", "sierra-lite", "riemersma"
    };
    char buf[64];
    size_t len;
    const char *aliased;
    if (!name)
        return NULL;
    while (isspace((unsigned char)*name))
        name++;
    len = strlen(name);
    while (len > 0 && isspace((unsigned char)name[len - 1]))
        len--;
    if (len == 0 || len >= sizeof(buf))
        return NULL;
    for (size_t i = 0; i < len; i++)
        buf[i] = (char)tolower((unsigned char)name[i]);
    buf[len] = '\0';
    aliased = alias_name(buf);
    if (aliased)
        return aliased;
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if (strcmp(buf, names[i]) == 0)
            return names[i];
    return NULL;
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

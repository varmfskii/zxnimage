#include "retro_internal.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

rgba_t rgb_from_8bit_byte(uint8_t value)
{
    if (get_verbose() > 1)
        fprintf(stderr, "rgb_from_8bit_byte(value=%u)\n", (unsigned)value);
    uint8_t r3 = (uint8_t)((value >> 5) & 7u);
    uint8_t g3 = (uint8_t)((value >> 2) & 7u);
    uint8_t b2 = (uint8_t)(value & 3u);
    uint8_t b3 = (uint8_t)((b2 << 1) | (b2 >> 1));
    rgba_t out;
    out.p[R] = (uint8_t)PAL3TO8(r3);
    out.p[G] = (uint8_t)PAL3TO8(g3);
    out.p[B] = (uint8_t)PAL3TO8(b3);
    out.p[A] = 255;
    return out;
}

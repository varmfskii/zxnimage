#include "retro_internal.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

rgba_t retro_9bit_bytes_to_rgb(uint8_t byte0, uint8_t byte1)
{
    uint8_t r3 = (uint8_t)((byte0 >> 5) & 7u);
    uint8_t g3 = (uint8_t)((byte0 >> 2) & 7u);
    uint8_t b3 = (uint8_t)(((byte0 & 3u) << 1) | (byte1 & 1u));
    rgba_t out;
    out.p[R] = (uint8_t)PAL3TO8(r3);
    out.p[G] = (uint8_t)PAL3TO8(g3);
    out.p[B] = (uint8_t)PAL3TO8(b3);
    out.p[A] = 255;
    return out;
}

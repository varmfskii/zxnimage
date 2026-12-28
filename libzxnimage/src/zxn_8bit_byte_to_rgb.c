#include "zxn_internal.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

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

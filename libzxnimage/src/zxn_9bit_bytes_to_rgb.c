#include "zxn_internal.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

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

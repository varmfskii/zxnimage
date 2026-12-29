#include "zxn_internal.h"

static uint8_t zxn_q2_local(uint8_t v)
{
    uint32_t q = ((uint32_t)v * 3u + 127u) / 255u;
    return (uint8_t)(q > 3u ? 3u : q);
}

uint8_t rgb_to_ulaplus_byte(rgba_t c)
{
    if (get_verbose() > 1)
        fprintf(stderr, "rgb_to_ulaplus_byte(c=0x%08x)\n", c.rgba);
    return (uint8_t)((PAL8TO3(c.p[G]) << 5) | (PAL8TO3(c.p[R]) << 2) |
                     zxn_q2_local(c.p[B]));
}

#include "zxn_internal.h"
#include <string.h>

int interleaved_offset(int y, int bx)
{
    return ((y & 0xC0) << 5) | ((y & 0x07) << 8) | ((y & 0x38) << 2) | bx;
}

int zxn_pack_sl2_320x256_linear(const uint8_t *indices, uint8_t *out)
{
    if (!indices || !out)
        return -1;
    for (int x = 0; x < 320; x++)
        for (int y = 0; y < 256; y++)
            out[(size_t)x * 256 + (size_t)y] = indices[(size_t)y * 320 + (size_t)x];
    return 0;
}

int zxn_build_ulaplus_extension(const zxn_rgb_t pal64[64], uint8_t out[64])
{
    if (!pal64 || !out)
        return -1;
    for (int i = 0; i < 64; i++)
        out[i] = zxn_rgb_to_ulaplus_byte(pal64[i]);
    return 0;
}

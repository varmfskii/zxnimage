#include "zxn_internal.h"
#include <string.h>

int interleaved_offset(int y, int bx)
{
    return ((y & 0xC0) << 5) | ((y & 0x07) << 8) | ((y & 0x38) << 2) | bx;
}

int pack_sl2_320(const uint8_t *indices, uint8_t *out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "pack_sl2_320(indices=%p, out=%p)\n",
                (const void *)indices,
                (const void *)out);
    if (!indices || !out)
        return -1;
    for (int x = 0; x < 320; x++)
        for (int y = 0; y < 256; y++)
            out[(size_t)x * 256 + (size_t)y] = indices[(size_t)y * 320 + (size_t)x];
    return 0;
}

int build_ulaplus(const rgba_t pal64[64], uint8_t out[64])
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "build_ulaplus(pal64=%p, out=%p)\n",
                (const void *)pal64,
                (const void *)out);
    if (!pal64 || !out)
        return -1;
    for (int i = 0; i < 64; i++)
        out[i] = rgb_to_ulaplus_byte(pal64[i]);
    return 0;
}

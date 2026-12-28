#include "retro_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

const int BAYER8[8][8] = ZXN_BAYER8_INIT;

int clamp_int(int v, int lo, int hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

int retro_legacy_dither_indexed(const rgb_t *img, const rgba_t *pal, int n,
                              const char *mode, double error_clamp,
                              uint8_t *indices_out, rgb_t *preview_out)
{
    return legacy_indexed_or_nibble(img, pal, n, mode, error_clamp, 0, indices_out, preview_out);
}

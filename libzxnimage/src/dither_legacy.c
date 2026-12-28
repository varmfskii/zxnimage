#include "zxn_internal.h"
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

long sq_rgb_dist(zxn_rgb_t a, zxn_rgb_t b)
{
    long dr = (long)a.r - b.r;
    long dg = (long)a.g - b.g;
    long db = (long)a.b - b.b;
    return dr * dr + dg * dg + db * db;
}

int zxn_legacy_dither_indexed(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                              const char *mode, double error_clamp,
                              uint8_t *indices_out, zxn_image_t *preview_out)
{
    return legacy_indexed_or_nibble(img, pal, n, mode, error_clamp, 0, indices_out, preview_out);
}

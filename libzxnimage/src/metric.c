#include "zxn_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

void zxn_rng_seed(zxn_rng_t *rng, uint64_t seed)
{
    /* splitmix64 to avoid zero state */
    uint64_t z = seed + 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    rng->state = z ^ (z >> 31);
    if (rng->state == 0)
        rng->state = 0x9E3779B97F4A7C15ULL;
}

uint64_t zxn_rng_u64(zxn_rng_t *rng)
{
    uint64_t x = rng->state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    rng->state = x;
    return x * 0x2545F4914F6CDD1DULL;
}

double zxn_rng_double(zxn_rng_t *rng)
{
    return (double)(zxn_rng_u64(rng) >> 11) * (1.0 / 9007199254740992.0);
}

int zxn_rng_below(zxn_rng_t *rng, int n)
{
    if (n <= 1)
        return 0;
    return (int)(zxn_rng_u64(rng) % (uint64_t)n);
}

int zxn_grid_size(int bits)
{
    return bits == 9 ? 512 : 256;
}

double zxn_linear_channel(uint8_t v)
{
    double c = (double)v / 255.0;
    if (c <= 0.04045)
        return c / 12.92;
    return pow((c + 0.055) / 1.055, 2.4);
}

double zxn_sq_dist_space(const double a[3], const double b[3])
{
    double dr = a[0] - b[0];
    double dg = a[1] - b[1];
    double db = a[2] - b[2];
    return dr * dr + dg * dg + db * db;
}

int zxn_metric_valid(zxn_metric_t m)
{
    return m == ZXN_METRIC_OKLAB || m == ZXN_METRIC_LINEAR || m == ZXN_METRIC_RGB;
}

int zxn_mode_8x1(const char *mode)
{
    if (!mode)
        return 0;
    return strcmp(mode, "shc") == 0 || strcmp(mode, "mlt") == 0 || strcmp(mode, "mc") == 0;
}

int zxn_mode_valid(const char *mode)
{
    if (!mode)
        return 0;
    return strcmp(mode, "scr") == 0 || strcmp(mode, "shc") == 0 ||
           strcmp(mode, "mlt") == 0 || strcmp(mode, "mc") == 0;
}

void zxn_grid_index_image(const zxn_image_t *img, int bits, int *gidx)
{
    size_t n = (size_t)img->w * (size_t)img->h;
    for (size_t i = 0; i < n; i++)
        gidx[i] = zxn_grid_index(img->px[i], bits);
}

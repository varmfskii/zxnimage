#include "zxn_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------- RNG helper */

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

int zxn_rng_weighted(zxn_rng_t *rng, const double *w, int n)
{
    double total = 0.0, r, acc = 0.0;
    int last = 0;
    for (int i = 0; i < n; i++) {
        if (w[i] > 0.0) {
            total += w[i];
            last = i;
        }
    }
    if (total <= 0.0)
        return n > 0 ? 0 : -1;
    r = zxn_rng_double(rng) * total;
    for (int i = 0; i < n; i++) {
        if (w[i] <= 0.0)
            continue;
        acc += w[i];
        if (acc >= r)
            return i;
    }
    return last;
}

/* ------------------------------------------------------------------- grid */

int zxn_grid_size(int bits)
{
    return bits == 9 ? 512 : 256;
}

void zxn_make_grid(int bits, zxn_rgb_t *grid)
{
    static const uint8_t lv[8] = {0, 36, 73, 109, 146, 182, 219, 255};
    int n = 0;
    if (bits == 9) {
        for (int r = 0; r < 8; r++)
            for (int g = 0; g < 8; g++)
                for (int b = 0; b < 8; b++)
                    grid[n++] = (zxn_rgb_t){lv[r], lv[g], lv[b]};
    } else {
        static const int bmap[4] = {0, 3, 5, 7};
        for (int r = 0; r < 8; r++)
            for (int g = 0; g < 8; g++)
                for (int b = 0; b < 4; b++)
                    grid[n++] = (zxn_rgb_t){lv[r], lv[g], lv[bmap[b]]};
    }
}

int zxn_grid_index(zxn_rgb_t c, int bits)
{
    zxn_rgb_t grid[ZXN_MAX_GRID];
    int n = zxn_grid_size(bits);
    int best = 0;
    long best_d = -1;
    zxn_make_grid(bits, grid);
    for (int i = 0; i < n; i++) {
        long dr = (long)c.r - grid[i].r;
        long dg = (long)c.g - grid[i].g;
        long db = (long)c.b - grid[i].b;
        long d = dr * dr + dg * dg + db * db;
        if (best_d < 0 || d < best_d) {
            best_d = d;
            best = i;
            if (d == 0)
                break;
        }
    }
    return best;
}

void zxn_grid_histogram(const zxn_image_t *img, int bits, double *w)
{
    int g = zxn_grid_size(bits);
    for (int i = 0; i < g; i++)
        w[i] = 0.0;
    if (!img || !img->px || img->w <= 0 || img->h <= 0)
        return;
    size_t n = (size_t)img->w * (size_t)img->h;
    for (size_t i = 0; i < n; i++)
        w[zxn_grid_index(img->px[i], bits)] += 1.0;
}

/* ---------------------------------------------------------------- metrics */

double zxn_linear_channel(uint8_t v)
{
    double c = (double)v / 255.0;
    if (c <= 0.04045)
        return c / 12.92;
    return pow((c + 0.055) / 1.055, 2.4);
}

void zxn_to_space(zxn_rgb_t c, zxn_metric_t metric, double out[3])
{
    double lin[3];
    if (metric == ZXN_METRIC_RGB) {
        out[0] = (double)c.r / 255.0;
        out[1] = (double)c.g / 255.0;
        out[2] = (double)c.b / 255.0;
        return;
    }
    lin[0] = zxn_linear_channel(c.r);
    lin[1] = zxn_linear_channel(c.g);
    lin[2] = zxn_linear_channel(c.b);
    if (metric == ZXN_METRIC_LINEAR) {
        out[0] = lin[0];
        out[1] = lin[1];
        out[2] = lin[2];
        return;
    }
    {
        double l = cbrt(0.4122214708 * lin[0] + 0.5363325363 * lin[1] + 0.0514459929 * lin[2]);
        double m = cbrt(0.2119034982 * lin[0] + 0.6806995451 * lin[1] + 0.1073969566 * lin[2]);
        double s = cbrt(0.0883024619 * lin[0] + 0.2817188376 * lin[1] + 0.6299787005 * lin[2]);
        out[0] = 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s;
        out[1] = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s;
        out[2] = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
    }
}

double zxn_sq_dist_space(const double a[3], const double b[3])
{
    double dr = a[0] - b[0];
    double dg = a[1] - b[1];
    double db = a[2] - b[2];
    return dr * dr + dg * dg + db * db;
}

int zxn_distance_matrix(const zxn_rgb_t *colors, int n, zxn_metric_t metric, double *d)
{
    double *space;
    if (n <= 0)
        return 0;
    space = malloc((size_t)n * 3 * sizeof(*space));
    if (!space)
        return -1;
    for (int i = 0; i < n; i++)
        zxn_to_space(colors[i], metric, space + (size_t)i * 3);
    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            d[(size_t)i * (size_t)n + (size_t)j] =
                zxn_sq_dist_space(space + (size_t)i * 3, space + (size_t)j * 3);
        }
    }
    free(space);
    return 0;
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

int zxn_cell_histograms(const int *gidx, int w, int h, int mode_8x1, int grid_size,
                        double *hist, int *ncell_out)
{
    int ncell = mode_8x1 ? h * 32 : (h / 8) * 32;
    *ncell_out = ncell;
    for (size_t i = 0; i < (size_t)ncell * (size_t)grid_size; i++)
        hist[i] = 0.0;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int cell = mode_8x1 ? (y * 32 + x / 8) : ((y / 8) * 32 + x / 8);
            int g = gidx[(size_t)y * (size_t)w + (size_t)x];
            if (cell >= 0 && cell < ncell && g >= 0 && g < grid_size)
                hist[(size_t)cell * (size_t)grid_size + (size_t)g] += 1.0;
        }
    }
    return 0;
}

int zxn_nearest_palette_rgb(zxn_rgb_t p, const zxn_rgb_t *pal, int n)
{
    int best = 0;
    long best_d = -1;
    for (int i = 0; i < n; i++) {
        long dr = (long)p.r - pal[i].r;
        long dg = (long)p.g - pal[i].g;
        long db = (long)p.b - pal[i].b;
        long d = dr * dr + dg * dg + db * db;
        if (best_d < 0 || d < best_d) {
            best_d = d;
            best = i;
            if (d == 0)
                break;
        }
    }
    return best;
}

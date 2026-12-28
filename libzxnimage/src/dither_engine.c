#include "zxn_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const nkernel_t NKERNELS[] = {
    {"floyd-steinberg", 16, 4, {{1,0,7},{-1,1,3},{0,1,5},{1,1,1}}},
    {"jarvis", 48, 12, {{1,0,7},{2,0,5},{-2,1,3},{-1,1,5},{0,1,7},{1,1,5},{2,1,3},
                         {-2,2,1},{-1,2,3},{0,2,5},{1,2,3},{2,2,1}}},
    {"stucki", 42, 12, {{1,0,8},{2,0,4},{-2,1,2},{-1,1,4},{0,1,8},{1,1,4},{2,1,2},
                         {-2,2,1},{-1,2,2},{0,2,4},{1,2,2},{2,2,1}}},
    {"burkes", 32, 7, {{1,0,8},{2,0,4},{-2,1,2},{-1,1,4},{0,1,8},{1,1,4},{2,1,2}}},
    {"sierra", 32, 10, {{1,0,5},{2,0,3},{-2,1,2},{-1,1,4},{0,1,5},{1,1,4},{2,1,2},
                         {-1,2,2},{0,2,3},{1,2,2}}},
    {"sierra2", 16, 7, {{1,0,4},{2,0,3},{-2,1,1},{-1,1,2},{0,1,3},{1,1,2},{2,1,1}}},
    {"sierra-lite", 4, 3, {{1,0,2},{-1,1,1},{0,1,1}}},
    {"atkinson", 8, 6, {{1,0,1},{2,0,1},{-1,1,1},{0,1,1},{1,1,1},{0,2,1}}}
};

void zxn_halftone4_ranks(int out[16])
{
    static const int ht[16] = {12, 5, 6, 13, 4, 0, 1, 7, 11, 3, 2, 8, 15, 10, 9, 14};
    memcpy(out, ht, sizeof(ht));
}

int algo_family(const char *algo)
{
    return zxn_dither_classify(algo);
}

double sqd3(const double a[3], const double b[3])
{
    double dr = a[0] - b[0];
    double dg = a[1] - b[1];
    double db = a[2] - b[2];
    return dr * dr + dg * dg + db * db;
}

const nkernel_t *find_kernel(const char *name)
{
    for (size_t i = 0; i < sizeof(NKERNELS) / sizeof(NKERNELS[0]); i++)
        if (strcmp(NKERNELS[i].name, name) == 0)
            return &NKERNELS[i];
    return NULL;
}

double clampd(double v, double lo, double hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

int zxn_dither_palette(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                       const zxn_dither_options_t *opt,
                       uint8_t *indices_out, zxn_image_t *preview_out)
{
    return dither_palette_impl(img, pal, n, opt, indices_out, preview_out);
}

int zxn_dither_pairs(const zxn_image_t *img, const zxn_rgb_t *ink,
                     const zxn_rgb_t *paper, const zxn_dither_options_t *opt,
                     uint8_t *mask_out, zxn_image_t *preview_out)
{
    return dither_pairs_impl(img, ink, paper, opt, mask_out, preview_out);
}

int zxn_dither_indexed_8bit(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                            const zxn_dither_options_t *opt,
                            uint8_t *indices_out, zxn_image_t *preview_out)
{
    return dither_palette_impl(img, pal, n, opt, indices_out, preview_out);
}

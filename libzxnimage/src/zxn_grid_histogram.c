#include "zxn_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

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

#include "retro_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

void zxn_grid_histogram(const rgb_t *img, int bits, double *w)
{
    int g = zxn_grid_size(bits);
    for (int i = 0; i < g; i++)
        w[i] = 0.0;
    if (!img || !img->dat || img->x <= 0 || img->y <= 0)
        return;
    size_t n = (size_t)img->x * (size_t)img->y;
    for (size_t i = 0; i < n; i++)
        w[zxn_grid_index(img->dat[0][i], bits)] += 1.0;
}

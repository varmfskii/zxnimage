#include "zxn_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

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

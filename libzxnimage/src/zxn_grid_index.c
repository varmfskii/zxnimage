#include "zxn_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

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

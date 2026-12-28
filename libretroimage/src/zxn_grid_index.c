#include "retro_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int zxn_grid_index(rgba_t c, int bits)
{
    rgba_t grid[ZXN_MAX_GRID];
    int n = zxn_grid_size(bits);
    int best = 0;
    long best_d = -1;
    zxn_make_grid(bits, grid);
    for (int i = 0; i < n; i++) {
        long dr = (long)c.p[R] - grid[i].p[R];
        long dg = (long)c.p[G] - grid[i].p[G];
        long db = (long)c.p[B] - grid[i].p[B];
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

#include "zxn_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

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

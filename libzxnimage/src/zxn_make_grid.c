#include "zxn_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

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
        static const int bmap[4] = {0, 2, 5, 7};
        for (int r = 0; r < 8; r++)
            for (int g = 0; g < 8; g++)
                for (int b = 0; b < 4; b++)
                    grid[n++] = (zxn_rgb_t){lv[r], lv[g], lv[bmap[b]]};
    }
}

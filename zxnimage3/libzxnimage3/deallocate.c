#include "zxnimage3.h"
#include <stdlib.h>

void free_rgb(rgb_t img) {
    free(img.px);
}

void free_pal(pal_t pal) {
    free(pal.dat);
}

void free_agrid(agrid_t grid) {
    free(grid.attr);
}

void free_ixed(ixed_t img) {
    free(img.idx);
}

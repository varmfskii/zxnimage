#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int bank_hist_build(const zxn_image_t *img, int mode_8x1, int bits, bank_hist_t *out)
{
    out->hp = NULL;
    out->gsize = zxn_grid_size(bits);
    out->ncell = mode_8x1 ? img->h * 32 : (img->h / 8) * 32;
    out->gp = 0;
    if (out->ncell <= 0)
        return -1;
    size_t npx = (size_t)img->w * (size_t)img->h;
    int *gidx = malloc(npx * sizeof(*gidx));
    double *full = malloc((size_t)out->ncell * (size_t)out->gsize * sizeof(*full));
    if (!gidx || !full) {
        free(gidx);
        free(full);
        return -1;
    }
    zxn_grid_index_image(img, bits, gidx);
    zxn_cell_histograms(gidx, img->w, img->h, mode_8x1, out->gsize, full, &out->ncell);
    free(gidx);
    int gp = 0;
    for (int g = 0; g < out->gsize; g++) {
        double sum = 0.0;
        for (int c = 0; c < out->ncell; c++)
            sum += full[(size_t)c * (size_t)out->gsize + (size_t)g];
        if (sum > 0.0)
            out->present[gp++] = g;
    }
    if (gp == 0) {
        free(full);
        return -1;
    }
    out->hp = malloc((size_t)out->ncell * (size_t)gp * sizeof(*out->hp));
    if (!out->hp) {
        free(full);
        return -1;
    }
    for (int c = 0; c < out->ncell; c++)
        for (int p = 0; p < gp; p++)
            out->hp[(size_t)c * (size_t)gp + (size_t)p] =
                full[(size_t)c * (size_t)out->gsize + (size_t)out->present[p]];
    out->gp = gp;
    free(full);
    return 0;
}

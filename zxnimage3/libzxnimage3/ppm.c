#include "zxnimage3.h"
#include <stdlib.h>

int load_ppm(const char *path, rgb_t *out_img) {
    if (!path || !out_img)
        return -1;

    FILE *fp = fopen(path, "rb");
    if (!fp)
        return -1;

    int cols = 0;
    int rows = 0;
    pixval maxval = 0;
    pixel **pixels = ppm_readppm(fp, &cols, &rows, &maxval);
    fclose(fp);

    if (!pixels || cols <= 0 || rows <= 0 || maxval == 0) {
        if (pixels)
            ppm_freearray(pixels, rows > 0 ? rows : 0);
        return -1;
    }

    size_t count = (size_t)cols * (size_t)rows;
    rgba_t *px = malloc(count * sizeof(*px));
    if (!px) {
        ppm_freearray(pixels, rows);
        return -1;
    }

    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < cols; x++) {
            pixel p = pixels[y][x];
            px[(size_t)y * (size_t)cols + (size_t)x] = (rgba_t){
                .r = (uint8_t)(((unsigned)PPM_GETR(p) * 255u + maxval / 2u) / maxval),
                .g = (uint8_t)(((unsigned)PPM_GETG(p) * 255u + maxval / 2u) / maxval),
                .b = (uint8_t)(((unsigned)PPM_GETB(p) * 255u + maxval / 2u) / maxval),
                .a = 255u
            };
        }
    }

    ppm_freearray(pixels, rows);

    out_img->w = cols;
    out_img->h = rows;
    out_img->px = px;
    return 0;
}

void free_ppm(rgb_t *img) {
    if (!img)
        return;
    free(img->px);
    img->px = NULL;
    img->w = 0;
    img->h = 0;
}

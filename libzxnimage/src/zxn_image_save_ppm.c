#include "zxn_internal.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int zxn_image_save_ppm(const char *path, const zxn_image_t *img)
{
    FILE *fp;
    size_t total;
    if (!path || !img || !img->px || img->w <= 0 || img->h <= 0)
        return -1;
    total = (size_t)img->w * (size_t)img->h;
    if ((size_t)img->w != total / (size_t)img->h)
        return -1;
    fp = fopen(path, "wb");
    if (!fp)
        return -1;
    if (fprintf(fp, "P6\n%d %d\n255\n", img->w, img->h) < 0) {
        fclose(fp);
        return -1;
    }
    for (size_t i = 0; i < total; i++) {
        if (fputc(img->px[i].r, fp) == EOF ||
            fputc(img->px[i].g, fp) == EOF ||
            fputc(img->px[i].b, fp) == EOF) {
            fclose(fp);
            return -1;
        }
    }
    return fclose(fp) == 0 ? 0 : -1;
}

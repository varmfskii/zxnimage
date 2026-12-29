#include "retro_internal.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int image_save_ppm(const char *path, const rgb_t *img)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "image_save_ppm(path=%s, img=%p)\n",
                path ? path : "(null)",
                (const void *)img);
    FILE *fp;
    size_t total;
    if (!path || !img || !img->dat || img->x <= 0 || img->y <= 0)
        return -1;
    total = (size_t)img->x * (size_t)img->y;
    if ((size_t)img->x != total / (size_t)img->y)
        return -1;
    fp = fopen(path, "wb");
    if (!fp)
        return -1;
    if (fprintf(fp, "P6\n%d %d\n255\n", img->x, img->y) < 0) {
        fclose(fp);
        return -1;
    }
    for (size_t i = 0; i < total; i++) {
        if (fputc(img->dat[0][i].p[R], fp) == EOF ||
            fputc(img->dat[0][i].p[G], fp) == EOF ||
            fputc(img->dat[0][i].p[B], fp) == EOF) {
            fclose(fp);
            return -1;
        }
    }
    return fclose(fp) == 0 ? 0 : -1;
}

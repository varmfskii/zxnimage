#include "conv_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int write_ppm(const char *path, const zxn_image_t *img) {
    FILE *fp = path ? fopen(path, "wb") : stdout;
    if (!fp) {
        fprintf(stderr, "%s: cannot open output: %s\n", g_prog,
                path ? path : "(stdout)");
        return -1;
    }
    if (fprintf(fp, "P6\n%d %d\n255\n", img->w, img->h) < 0) {
        if (path)
            fclose(fp);
        return -1;
    }
    size_t n = (size_t)img->w * (size_t)img->h;
    int rc = 0;
    for (size_t i = 0; i < n; i++) {
        uint8_t rgb[3] = {img->px[i].r, img->px[i].g, img->px[i].b};
        if (fwrite(rgb, 1, 3, fp) != 3) {
            rc = -1;
            break;
        }
    }
    if (path) {
        if (fclose(fp) != 0)
            rc = -1;
    } else if (fflush(fp) != 0) {
        rc = -1;
    }
    if (rc != 0)
        fprintf(stderr, "%s: write failed: %s\n", g_prog,
                path ? path : "(stdout)");
    return rc;
}

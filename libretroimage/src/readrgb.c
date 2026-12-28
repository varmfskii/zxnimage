#include "retro_internal.h"
#include "legacy_pam.h"
#include <stdlib.h>
#include <string.h>

rgb_t readrgb(struct pam *inpam)
{
    rgb_t rgb;
    uint32_t *row;
    int w, h, depth, r, c, d;
    memset(&rgb, 0, sizeof(rgb));
    if (!inpam || !inpam->file || inpam->width <= 0 || inpam->height <= 0)
        return rgb;
    w = inpam->width;
    h = inpam->height;
    depth = inpam->depth ? (int)inpam->depth : 1;
    row = (uint32_t *)malloc((size_t)w * (size_t)depth * sizeof(*row));
    if (!row)
        return rgb;
    if (get_verbose() > 1)
        fprintf(stderr, "readrgb(%p)\n", (void *)inpam);
    rgb = new_rgb(w, h, depth == 1 ? (inpam->maxval ? (int)inpam->maxval : 1) : 0);
    if ((rgb.gray && !rgb.gdat) || (!rgb.gray && !rgb.dat)) {
        free(row);
        memset(&rgb, 0, sizeof(rgb));
        return rgb;
    }
    for (r = 0; r < h; r++) {
        if (pam_read_row(inpam, row, w, depth) != 0) {
            free(row);
            free_rgb(rgb);
            memset(&rgb, 0, sizeof(rgb));
            return rgb;
        }
        if (rgb.gray) {
            for (c = 0; c < w; c++)
                rgb.gdat[r][c] = inpam->maxval ?
                    (uint8_t)(255u * row[c] / inpam->maxval) : 0;
        } else {
            for (c = 0; c < w; c++) {
                for (d = 0; d < 3; d++)
                    rgb.dat[r][c].p[d] = inpam->maxval ?
                        (uint8_t)(255u * row[c * depth + d] / inpam->maxval) : 0;
                rgb.dat[r][c].p[3] = 255;
            }
        }
    }
    free(row);
    if (get_verbose() > 1)
        fprintf(stderr, "return rgb_t: %dx%d\n", rgb.x, rgb.y);
    return rgb;
}

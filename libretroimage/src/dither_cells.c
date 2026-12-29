#include "retro_internal.h"
#include <stdlib.h>

int dither_cells(const rgb_t *img, const rgba_t *cell_ink,
                       const rgba_t *cell_paper, int cell_w, int cell_h,
                       const retro_dither_options_t *opt,
                       uint8_t *mask_out, rgb_t *preview_out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "dither_cells(img=%p, cell_ink=%p, cell_paper=%p, cell_w=%d, cell_h=%d, opt=%p, mask_out=%p, preview_out=%p)\n",
                (const void *)img,
                (const void *)cell_ink,
                (const void *)cell_paper,
                cell_w,
                cell_h,
                (const void *)opt,
                (const void *)mask_out,
                (const void *)preview_out);
    int cols;
    size_t total;
    rgba_t *ink, *paper;
    if (!img || !img->dat || img->x <= 0 || img->y <= 0 || !cell_ink ||
        !cell_paper || cell_w <= 0 || cell_h <= 0 || img->x % cell_w != 0 ||
        img->y % cell_h != 0 || !opt || !mask_out)
        return -1;
    cols = img->x / cell_w;
    total = (size_t)img->x * (size_t)img->y;
    ink = malloc(total * sizeof(*ink));
    paper = malloc(total * sizeof(*paper));
    if (!ink || !paper) {
        free(ink);
        free(paper);
        return -1;
    }
    for (int y = 0; y < img->y; y++) {
        for (int x = 0; x < img->x; x++) {
            size_t cell = (size_t)(y / cell_h) * (size_t)cols + (size_t)(x / cell_w);
            size_t pixel = (size_t)y * (size_t)img->x + (size_t)x;
            ink[pixel] = cell_ink[cell];
            paper[pixel] = cell_paper[cell];
        }
    }
    int rc = dither_pairs_impl(img, ink, paper, opt, mask_out, preview_out);
    free(ink);
    free(paper);
    return rc;
}

#include "zxn_internal.h"
#include <stdlib.h>
#include <string.h>

int dither_attribute_cells(const rgb_t *img,
                               const uint8_t *attr_scanlines_192x32,
                               const zxn_attr_ctx_t *ctx,
                               const zxn_dither_options_t *opt,
                               uint8_t *bitmap_grid_out, rgb_t *preview_out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "dither_attribute_cells(img=%p, attr_scanlines_192x32=%p, ctx=%p, opt=%p, bitmap_grid_out=%p, preview_out=%p)\n",
                (const void *)img,
                (const void *)attr_scanlines_192x32,
                (const void *)ctx,
                (const void *)opt,
                (const void *)bitmap_grid_out,
                (const void *)preview_out);
    if (!img || !img->dat || !attr_scanlines_192x32 || !ctx || !opt ||
        !bitmap_grid_out || img->x != 256 || img->y != 192)
        return -1;
    size_t ncells = 192u * 32u;
    rgba_t *cell_ink = malloc(ncells * sizeof(*cell_ink));
    rgba_t *cell_paper = malloc(ncells * sizeof(*cell_paper));
    uint8_t *mask = malloc((size_t)256 * 192);
    if (!cell_ink || !cell_paper || !mask) {
        free(cell_ink);
        free(cell_paper);
        free(mask);
        return -1;
    }
    for (int y = 0; y < 192; y++) {
        for (int bx = 0; bx < 32; bx++) {
            size_t cell = (size_t)y * 32u + (size_t)bx;
            decode_attribute_colors(attr_scanlines_192x32[cell], ctx,
                                        &cell_ink[cell], &cell_paper[cell]);
        }
    }
    int rc = dither_cells(img, cell_ink, cell_paper, 8, 1, opt,
                                mask, preview_out);
    if (rc == 0) {
        for (int by = 0; by < 24; by++) {
            for (int bx = 0; bx < 32; bx++) {
                for (int dy = 0; dy < 8; dy++) {
                    int y = by * 8 + dy;
                    uint8_t row_byte = 0;
                    for (int dx = 0; dx < 8; dx++)
                        if (mask[(size_t)y * 256 + (size_t)(bx * 8 + dx)])
                            row_byte |= (uint8_t)(1u << (7 - dx));
                    bitmap_grid_out[((size_t)by * 32 + (size_t)bx) * 8 + (size_t)dy] =
                        row_byte;
                }
            }
        }
    }
    free(cell_ink);
    free(cell_paper);
    free(mask);
    return rc;
}

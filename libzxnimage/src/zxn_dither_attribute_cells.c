#include "zxn_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int zxn_dither_attribute_cells(const zxn_image_t *img,
                               const uint8_t *attr_scanlines_192x32,
                               const zxn_attr_ctx_t *ctx,
                               const zxn_dither_options_t *opt,
                               uint8_t *bitmap_grid_out, zxn_image_t *preview_out)
{
    int w = 256, h = 192;
    if (!img || !img->px || !attr_scanlines_192x32 || !ctx || !bitmap_grid_out ||
        img->w != w || img->h != h)
        return -1;
    size_t total = (size_t)w * (size_t)h;
    zxn_rgb_t *ink = malloc(total * sizeof(*ink));
    zxn_rgb_t *paper = malloc(total * sizeof(*paper));
    uint8_t *mask = malloc(total);
    uint8_t *packed = malloc((size_t)h * 32);
    if (!ink || !paper || !mask || !packed) {
        free(ink); free(paper); free(mask); free(packed);
        return -1;
    }
    for (int y = 0; y < h; y++) {
        for (int bx = 0; bx < 32; bx++) {
            zxn_rgb_t ci, cp;
            zxn_decode_attribute_colors(attr_scanlines_192x32[(size_t)y * 32 + (size_t)bx],
                                        ctx, &ci, &cp);
            for (int dx = 0; dx < 8; dx++) {
                size_t idx = (size_t)y * 256 + (size_t)(bx * 8 + dx);
                ink[idx] = ci;
                paper[idx] = cp;
            }
        }
    }
    int rc = dither_pairs_impl(img, ink, paper, opt, mask, preview_out);
    if (rc == 0) {
        for (int y = 0; y < h; y++)
            for (int bx = 0; bx < 32; bx++) {
                uint8_t byte_val = 0;
                for (int dx = 0; dx < 8; dx++)
                    if (mask[(size_t)y * 256 + (size_t)(bx * 8 + dx)])
                        byte_val |= (uint8_t)(1u << (7 - dx));
                packed[(size_t)y * 32 + (size_t)bx] = byte_val;
            }
        for (int by = 0; by < 24; by++)
            for (int bx = 0; bx < 32; bx++)
                for (int dy = 0; dy < 8; dy++)
                    bitmap_grid_out[((size_t)by * 32 + (size_t)bx) * 8 + (size_t)dy] =
                        packed[(size_t)(by * 8 + dy) * 32 + (size_t)bx];
    }
    free(ink); free(paper); free(mask); free(packed);
    return rc;
}

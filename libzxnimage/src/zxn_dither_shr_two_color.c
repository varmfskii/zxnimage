#include "zxn_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int zxn_dither_shr_two_color(const zxn_image_t *img, zxn_rgb_t c_paper,
                             zxn_rgb_t c_ink, const zxn_dither_options_t *opt,
                             uint8_t *linear_bitmap_out, zxn_image_t *preview_out)
{
    int w = 512, h = 192;
    if (!img || !img->px || !linear_bitmap_out || img->w != w || img->h != h)
        return -1;
    size_t total = (size_t)w * (size_t)h;
    zxn_rgb_t *ink = malloc(total * sizeof(*ink));
    zxn_rgb_t *paper = malloc(total * sizeof(*paper));
    uint8_t *mask = malloc(total);
    if (!ink || !paper || !mask) {
        free(ink); free(paper); free(mask);
        return -1;
    }
    for (size_t i = 0; i < total; i++) { ink[i] = c_ink; paper[i] = c_paper; }
    int rc = dither_pairs_impl(img, ink, paper, opt, mask, preview_out);
    if (rc == 0) {
        for (int y = 0; y < h; y++) {
            for (int bx = 0; bx < 64; bx++) {
                uint8_t byte_val = 0;
                for (int dx = 0; dx < 8; dx++)
                    if (mask[(size_t)y * 512 + (size_t)(bx * 8 + dx)])
                        byte_val |= (uint8_t)(1u << (7 - dx));
                linear_bitmap_out[(size_t)y * 64 + (size_t)bx] = byte_val;
            }
        }
    }
    free(ink); free(paper); free(mask);
    return rc;
}

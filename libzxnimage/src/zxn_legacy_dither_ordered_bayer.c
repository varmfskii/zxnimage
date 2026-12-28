#include "zxn_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int zxn_legacy_dither_ordered_bayer(const rgb_t *img,
                                    const uint8_t *attr_scanlines_192x32,
                                    const zxn_attr_ctx_t *ctx, int use_bayer,
                                    uint8_t *bitmap_grid_out, rgb_t *preview_out)
{
    if (!img || !img->dat || !attr_scanlines_192x32 || !ctx || !bitmap_grid_out ||
        img->x != 256 || img->y != 192)
        return -1;
    rgba_t *preview = NULL;
    if (preview_out) {
        *preview_out = zxn_image_alloc(256, 192);
        if (!preview_out->dat) return -1;
        preview = preview_out->dat[0];
    }
    for (int by = 0; by < 24; by++) {
        int y0 = by * 8;
        for (int bx = 0; bx < 32; bx++) {
            int x0 = bx * 8;
            uint8_t cell_bytes[8];
            for (int dy = 0; dy < 8; dy++) {
                int y = y0 + dy;
                rgba_t c_ink, c_paper;
                zxn_decode_attribute_colors(attr_scanlines_192x32[(size_t)y * 32 + (size_t)bx],
                                            ctx, &c_ink, &c_paper);
                double abx = (double)c_ink.p[R] - c_paper.p[R];
                double aby = (double)c_ink.p[G] - c_paper.p[G];
                double abz = (double)c_ink.p[B] - c_paper.p[B];
                double ab_len_sq = abx * abx + aby * aby + abz * abz;
                uint8_t row_byte = 0;
                for (int dx = 0; dx < 8; dx++) {
                    rgba_t p = img->dat[0][(size_t)y * 256 + (size_t)(x0 + dx)];
                    int use_ink;
                    if (!use_bayer) {
                        use_ink = col_dist(p, c_ink) < col_dist(p, c_paper);
                    } else {
                        double t = 0.0;
                        if (ab_len_sq != 0.0) {
                            double apx = (double)p.p[R] - c_paper.p[R];
                            double apy = (double)p.p[G] - c_paper.p[G];
                            double apz = (double)p.p[B] - c_paper.p[B];
                            t = (apx * abx + apy * aby + apz * abz) / ab_len_sq;
                            if (t < 0.0) t = 0.0;
                            else if (t > 1.0) t = 1.0;
                        }
                        double thr = ((double)BAYER8[dy][dx] + 0.5) / 64.0;
                        use_ink = t > thr;
                    }
                    if (use_ink) {
                        row_byte |= (uint8_t)(1u << (7 - dx));
                        if (preview) preview[(size_t)y * 256 + (size_t)(x0 + dx)] = c_ink;
                    } else {
                        if (preview) preview[(size_t)y * 256 + (size_t)(x0 + dx)] = c_paper;
                    }
                }
                cell_bytes[dy] = row_byte;
            }
            memcpy(bitmap_grid_out + ((size_t)by * 32 + (size_t)bx) * 8, cell_bytes, 8);
        }
    }
    return 0;
}

#include "zxn_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int zxn_legacy_dither_error_diffusion(const zxn_image_t *img,
                                      const uint8_t *attr_scanlines_192x32,
                                      const zxn_attr_ctx_t *ctx, const char *kernel,
                                      double error_clamp,
                                      uint8_t *bitmap_grid_out, zxn_image_t *preview_out)
{
    const char *canon;
    const tap_t *taps;
    int ntaps;
    int w = 256, h = 192;
    if (!img || !img->px || !attr_scanlines_192x32 || !ctx || !bitmap_grid_out ||
        img->w != w || img->h != h || !isfinite(error_clamp) || error_clamp < 0.0)
        return -1;
    canon = zxn_dither_canonical(kernel);
    if (!canon) return -1;
    if (get_legacy_kernel(canon, &taps, &ntaps) != 0)
        return -1;
    size_t total = (size_t)w * (size_t)h;
    double *buf = malloc(total * 3 * sizeof(*buf));
    uint8_t *bit_plane = calloc(total, 1);
    zxn_rgb_t *cell_ink = malloc(total * sizeof(*cell_ink));
    zxn_rgb_t *cell_pap = malloc(total * sizeof(*cell_pap));
    if (!buf || !bit_plane || !cell_ink || !cell_pap) {
        free(buf); free(bit_plane); free(cell_ink); free(cell_pap);
        return -1;
    }
    for (size_t i = 0; i < total; i++) {
        buf[i * 3 + 0] = (double)img->px[i].r;
        buf[i * 3 + 1] = (double)img->px[i].g;
        buf[i * 3 + 2] = (double)img->px[i].b;
    }
    for (int y = 0; y < h; y++)
        for (int bx = 0; bx < 32; bx++) {
            zxn_rgb_t ci, cp;
            zxn_decode_attribute_colors(attr_scanlines_192x32[(size_t)y * 32 + (size_t)bx],
                                        ctx, &ci, &cp);
            for (int dx = 0; dx < 8; dx++) {
                cell_ink[(size_t)y * 256 + (size_t)(bx * 8 + dx)] = ci;
                cell_pap[(size_t)y * 256 + (size_t)(bx * 8 + dx)] = cp;
            }
        }
    zxn_rgb_t *preview = NULL;
    if (preview_out) {
        *preview_out = zxn_image_alloc(w, h);
        if (!preview_out->px) {
            free(buf); free(bit_plane); free(cell_ink); free(cell_pap);
            return -1;
        }
        preview = preview_out->px;
    }
    for (int y = 0; y < h; y++) {
        int dir = (y % 2 == 0) ? 1 : -1;
        int start = dir > 0 ? 0 : w - 1;
        int end = dir > 0 ? w : -1;
        for (int x = start; x != end; x += dir) {
            size_t idx = (size_t)y * (size_t)w + (size_t)x;
            zxn_rgb_t orig = img->px[idx];
            double tr = fmax((double)orig.r - error_clamp,
                             fmin((double)orig.r + error_clamp, buf[idx * 3 + 0]));
            double tg = fmax((double)orig.g - error_clamp,
                             fmin((double)orig.g + error_clamp, buf[idx * 3 + 1]));
            double tb = fmax((double)orig.b - error_clamp,
                             fmin((double)orig.b + error_clamp, buf[idx * 3 + 2]));
            zxn_rgb_t ci = cell_ink[idx];
            zxn_rgb_t cp = cell_pap[idx];
            double dri = tr - ci.r, dgi = tg - ci.g, dbi = tb - ci.b;
            double drp = tr - cp.r, dgp = tg - cp.g, dbp = tb - cp.b;
            double dist_ink = dri * dri + dgi * dgi + dbi * dbi;
            double dist_paper = drp * drp + dgp * dgp + dbp * dbp;
            zxn_rgb_t chosen;
            double er, eg, eb;
            if (dist_ink < dist_paper) {
                chosen = ci;
                bit_plane[idx] = 1;
                er = dri; eg = dgi; eb = dbi;
            } else {
                chosen = cp;
                er = drp; eg = dgp; eb = dbp;
            }
            if (preview) preview[idx] = chosen;
            for (int k = 0; k < ntaps; k++) {
                int nx = x + taps[k].dx * dir;
                int ny = y + taps[k].dy;
                if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                    size_t ni = (size_t)ny * (size_t)w + (size_t)nx;
                    buf[ni * 3 + 0] += er * taps[k].w;
                    buf[ni * 3 + 1] += eg * taps[k].w;
                    buf[ni * 3 + 2] += eb * taps[k].w;
                }
            }
        }
    }
    for (int by = 0; by < 24; by++) {
        int y0 = by * 8;
        for (int bx = 0; bx < 32; bx++) {
            int x0 = bx * 8;
            for (int dy = 0; dy < 8; dy++) {
                uint8_t row_byte = 0;
                for (int dx = 0; dx < 8; dx++)
                    if (bit_plane[(size_t)(y0 + dy) * 256 + (size_t)(x0 + dx)])
                        row_byte |= (uint8_t)(1u << (7 - dx));
                bitmap_grid_out[((size_t)by * 32 + (size_t)bx) * 8 + (size_t)dy] = row_byte;
            }
        }
    }
    free(buf);
    free(bit_plane);
    free(cell_ink);
    free(cell_pap);
    return 0;
}

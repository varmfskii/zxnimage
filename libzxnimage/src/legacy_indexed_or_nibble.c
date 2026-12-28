#include "zxn_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int legacy_indexed_or_nibble(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                                    const char *mode, double error_clamp, int nibble,
                                    uint8_t *indices_out, zxn_image_t *preview_out)
{
    const char *canon;
    int w, h, npal;
    zxn_rgb_t out_pal[16];
    if (!img || !img->px || !pal || n <= 0 || n > 256 || !indices_out ||
        img->w <= 0 || img->h <= 0 || !isfinite(error_clamp) || error_clamp < 0.0)
        return -1;
    canon = zxn_dither_canonical(mode);
    if (!canon)
        return -1;
    if (strcmp(canon, "none") != 0 && strcmp(canon, "bayer") != 0 &&
        strcmp(canon, "floyd-steinberg") != 0 && strcmp(canon, "atkinson") != 0)
        return -1;
    w = img->w;
    h = img->h;
    npal = nibble ? (n < 16 ? n : 16) : n;
    if (npal <= 0) return -1;
    if (nibble) {
        if (w % 2 != 0) return -1;
        for (int i = 0; i < npal; i++) out_pal[i] = pal[i];
    }
    zxn_rgb_t *preview = NULL;
    if (preview_out) {
        *preview_out = zxn_image_alloc(w, h);
        if (!preview_out->px) return -1;
        preview = preview_out->px;
    }
    if (strcmp(canon, "none") == 0 || strcmp(canon, "bayer") == 0) {
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                zxn_rgb_t p = img->px[(size_t)y * (size_t)w + (size_t)x];
                zxn_rgb_t sample = p;
                if (strcmp(canon, "bayer") == 0) {
                    double bias = ((double)(BAYER8[y & 7][x & 7] + 0.5) / 64.0 - 0.5) * 48.0;
                    sample.r = (uint8_t)clamp_int((int)rint((double)p.r + bias), 0, 255);
                    sample.g = (uint8_t)clamp_int((int)rint((double)p.g + bias), 0, 255);
                    sample.b = (uint8_t)clamp_int((int)rint((double)p.b + bias), 0, 255);
                }
                int idx = nearest_pal(sample, nibble ? out_pal : pal, npal);
                if (nibble) idx &= 0x0F;
                indices_out[(size_t)y * (size_t)w + (size_t)x] = (uint8_t)idx;
                if (preview)
                    preview[(size_t)y * (size_t)w + (size_t)x] = nibble ? out_pal[idx] : pal[idx];
            }
        }
        return 0;
    }
    const tap_t *taps;
    int ntaps;
    if (get_legacy_kernel(canon, &taps, &ntaps) != 0) {
        if (preview_out) zxn_image_free(preview_out);
        return -1;
    }
    size_t total = (size_t)w * (size_t)h;
    double *buf = malloc(total * 3 * sizeof(*buf));
    if (!buf) {
        if (preview_out) zxn_image_free(preview_out);
        return -1;
    }
    for (size_t i = 0; i < total; i++) {
        buf[i * 3 + 0] = (double)img->px[i].r;
        buf[i * 3 + 1] = (double)img->px[i].g;
        buf[i * 3 + 2] = (double)img->px[i].b;
    }
    const zxn_rgb_t *use_pal = nibble ? out_pal : pal;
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
            zxn_rgb_t sample;
            sample.r = (uint8_t)clamp_int((int)rint(tr), 0, 255);
            sample.g = (uint8_t)clamp_int((int)rint(tg), 0, 255);
            sample.b = (uint8_t)clamp_int((int)rint(tb), 0, 255);
            int pidx = nearest_pal(sample, use_pal, npal);
            if (nibble) pidx &= 0x0F;
            zxn_rgb_t chosen = use_pal[pidx];
            indices_out[idx] = (uint8_t)pidx;
            if (preview) preview[idx] = chosen;
            double er = tr - (double)chosen.r;
            double eg = tg - (double)chosen.g;
            double eb = tb - (double)chosen.b;
            for (int t = 0; t < ntaps; t++) {
                int nx = x + taps[t].dx * dir;
                int ny = y + taps[t].dy;
                if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                    size_t ni = (size_t)ny * (size_t)w + (size_t)nx;
                    buf[ni * 3 + 0] += er * taps[t].w;
                    buf[ni * 3 + 1] += eg * taps[t].w;
                    buf[ni * 3 + 2] += eb * taps[t].w;
                }
            }
        }
    }
    free(buf);
    return 0;
}

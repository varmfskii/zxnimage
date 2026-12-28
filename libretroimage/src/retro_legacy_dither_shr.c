#include "retro_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int retro_legacy_dither_shr(const rgb_t *img, rgba_t c_paper, rgba_t c_ink,
                          const char *mode, double error_clamp,
                          uint8_t *bitmap_out, rgb_t *preview_out)
{
    const char *canon;
    int w = 512, h = 192;
    if (!img || !img->dat || !bitmap_out || img->x != w || img->y != h ||
        !isfinite(error_clamp) || error_clamp < 0.0)
        return -1;
    canon = retro_dither_canonical(mode);
    if (!canon) return -1;
    if (strcmp(canon, "none") != 0 && strcmp(canon, "bayer") != 0 &&
        strcmp(canon, "floyd-steinberg") != 0 && strcmp(canon, "atkinson") != 0)
        return -1;
    size_t total = (size_t)w * (size_t)h;
    uint8_t *bits = calloc(total, 1);
    if (!bits) return -1;
    rgba_t *preview = NULL;
    if (preview_out) {
        *preview_out = retro_image_alloc(w, h);
        if (!preview_out->dat) { free(bits); return -1; }
        preview = preview_out->dat[0];
    }
    if (strcmp(canon, "none") == 0) {
        for (size_t i = 0; i < total; i++) {
            rgba_t p = img->dat[0][i];
            if (col_dist(p, c_ink) < col_dist(p, c_paper)) {
                bits[i] = 1;
                if (preview) preview[i] = c_ink;
            } else {
                if (preview) preview[i] = c_paper;
            }
        }
    } else if (strcmp(canon, "bayer") == 0) {
        double abx = (double)c_ink.p[R] - c_paper.p[R];
        double aby = (double)c_ink.p[G] - c_paper.p[G];
        double abz = (double)c_ink.p[B] - c_paper.p[B];
        double ab_len_sq = abx * abx + aby * aby + abz * abz;
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                rgba_t p = img->dat[0][(size_t)y * (size_t)w + (size_t)x];
                double t = 0.0;
                if (ab_len_sq != 0.0) {
                    double apx = (double)p.p[R] - c_paper.p[R];
                    double apy = (double)p.p[G] - c_paper.p[G];
                    double apz = (double)p.p[B] - c_paper.p[B];
                    t = (apx * abx + apy * aby + apz * abz) / ab_len_sq;
                    if (t < 0.0) t = 0.0;
                    else if (t > 1.0) t = 1.0;
                }
                double thr = ((double)BAYER8[y & 7][x & 7] + 0.5) / 64.0;
                if (t > thr) {
                    bits[(size_t)y * (size_t)w + (size_t)x] = 1;
                    if (preview) preview[(size_t)y * (size_t)w + (size_t)x] = c_ink;
                } else {
                    if (preview) preview[(size_t)y * (size_t)w + (size_t)x] = c_paper;
                }
            }
        }
    } else {
        const tap_t *taps;
        int ntaps;
        if (get_legacy_kernel(canon, &taps, &ntaps) != 0) {
            free(bits);
            if (preview_out) retro_image_free(preview_out);
            return -1;
        }
        double *buf = malloc(total * 3 * sizeof(*buf));
        if (!buf) {
            free(bits);
            if (preview_out) retro_image_free(preview_out);
            return -1;
        }
        for (size_t i = 0; i < total; i++) {
            buf[i * 3 + 0] = (double)img->dat[0][i].p[R];
            buf[i * 3 + 1] = (double)img->dat[0][i].p[G];
            buf[i * 3 + 2] = (double)img->dat[0][i].p[B];
        }
        for (int y = 0; y < h; y++) {
            int dir = (y % 2 == 0) ? 1 : -1;
            int start = dir > 0 ? 0 : w - 1;
            int end = dir > 0 ? w : -1;
            for (int x = start; x != end; x += dir) {
                size_t idx = (size_t)y * (size_t)w + (size_t)x;
                rgba_t orig = img->dat[0][idx];
                double tr = fmax((double)orig.p[R] - error_clamp,
                                 fmin((double)orig.p[R] + error_clamp, buf[idx * 3 + 0]));
                double tg = fmax((double)orig.p[G] - error_clamp,
                                 fmin((double)orig.p[G] + error_clamp, buf[idx * 3 + 1]));
                double tb = fmax((double)orig.p[B] - error_clamp,
                                 fmin((double)orig.p[B] + error_clamp, buf[idx * 3 + 2]));
                double dri = tr - c_ink.p[R], dgi = tg - c_ink.p[G], dbi = tb - c_ink.p[B];
                double drp = tr - c_paper.p[R], dgp = tg - c_paper.p[G], dbp = tb - c_paper.p[B];
                double dist_ink = dri * dri + dgi * dgi + dbi * dbi;
                double dist_paper = drp * drp + dgp * dgp + dbp * dbp;
                rgba_t chosen;
                double er, eg, eb;
                if (dist_ink < dist_paper) {
                    chosen = c_ink;
                    bits[idx] = 1;
                    er = dri; eg = dgi; eb = dbi;
                } else {
                    chosen = c_paper;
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
        free(buf);
    }
    for (int y = 0; y < h; y++) {
        for (int bx = 0; bx < 64; bx++) {
            uint8_t byte_val = 0;
            for (int dx = 0; dx < 8; dx++)
                if (bits[(size_t)y * (size_t)w + (size_t)(bx * 8 + dx)])
                    byte_val |= (uint8_t)(1u << (7 - dx));
            bitmap_out[(size_t)y * 64 + (size_t)bx] = byte_val;
        }
    }
    free(bits);
    return 0;
}

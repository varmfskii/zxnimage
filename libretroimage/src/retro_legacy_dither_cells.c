#include "retro_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int retro_legacy_dither_cells(const rgb_t *img, const rgba_t *cell_ink,
                              const rgba_t *cell_paper, int cell_w, int cell_h,
                              const char *mode, double error_clamp,
                              uint8_t *mask_out, rgb_t *preview_out)
{
    const char *canon;
    int cols, w, h;
    size_t total;
    rgba_t *preview = NULL;
    if (!img || !img->dat || img->x <= 0 || img->y <= 0 || !cell_ink ||
        !cell_paper || cell_w <= 0 || cell_h <= 0 || img->x % cell_w != 0 ||
        img->y % cell_h != 0 || !mask_out || !isfinite(error_clamp) ||
        error_clamp < 0.0)
        return -1;
    canon = retro_dither_canonical(mode);
    if (!canon)
        return -1;
    if (strcmp(canon, "none") != 0 && strcmp(canon, "bayer") != 0 &&
        strcmp(canon, "floyd-steinberg") != 0 && strcmp(canon, "atkinson") != 0)
        return -1;
    w = img->x;
    h = img->y;
    cols = w / cell_w;
    total = (size_t)w * (size_t)h;

    if (strcmp(canon, "none") == 0 || strcmp(canon, "bayer") == 0) {
        if (preview_out) {
            *preview_out = retro_image_alloc(w, h);
            if (!preview_out->dat)
                return -1;
            preview = preview_out->dat[0];
        }
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                size_t cell = (size_t)(y / cell_h) * (size_t)cols + (size_t)(x / cell_w);
                rgba_t ci = cell_ink[cell];
                rgba_t cp = cell_paper[cell];
                rgba_t p = img->dat[0][(size_t)y * (size_t)w + (size_t)x];
                int use_ink;
                if (strcmp(canon, "none") == 0) {
                    use_ink = col_dist(p, ci) < col_dist(p, cp);
                } else {
                    double abx = (double)ci.p[R] - cp.p[R];
                    double aby = (double)ci.p[G] - cp.p[G];
                    double abz = (double)ci.p[B] - cp.p[B];
                    double ab_len_sq = abx * abx + aby * aby + abz * abz;
                    double t = 0.0;
                    if (ab_len_sq != 0.0) {
                        double apx = (double)p.p[R] - cp.p[R];
                        double apy = (double)p.p[G] - cp.p[G];
                        double apz = (double)p.p[B] - cp.p[B];
                        t = (apx * abx + apy * aby + apz * abz) / ab_len_sq;
                        if (t < 0.0) t = 0.0;
                        else if (t > 1.0) t = 1.0;
                    }
                    double thr = ((double)BAYER8[y & 7][x & 7] + 0.5) / 64.0;
                    use_ink = t > thr;
                }
                size_t idx = (size_t)y * (size_t)w + (size_t)x;
                mask_out[idx] = (uint8_t)use_ink;
                if (preview)
                    preview[idx] = use_ink ? ci : cp;
            }
        }
        return 0;
    }

    const tap_t *taps;
    int ntaps;
    if (get_legacy_kernel(canon, &taps, &ntaps) != 0)
        return -1;
    double *buf = malloc(total * 3 * sizeof(*buf));
    rgba_t *cell_i = malloc(total * sizeof(*cell_i));
    rgba_t *cell_p = malloc(total * sizeof(*cell_p));
    if (!buf || !cell_i || !cell_p) {
        free(buf);
        free(cell_i);
        free(cell_p);
        return -1;
    }
    if (preview_out) {
        *preview_out = retro_image_alloc(w, h);
        if (!preview_out->dat) {
            free(buf);
            free(cell_i);
            free(cell_p);
            return -1;
        }
        preview = preview_out->dat[0];
    }
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            size_t cell = (size_t)(y / cell_h) * (size_t)cols + (size_t)(x / cell_w);
            size_t idx = (size_t)y * (size_t)w + (size_t)x;
            cell_i[idx] = cell_ink[cell];
            cell_p[idx] = cell_paper[cell];
            buf[idx * 3 + 0] = (double)img->dat[0][idx].p[R];
            buf[idx * 3 + 1] = (double)img->dat[0][idx].p[G];
            buf[idx * 3 + 2] = (double)img->dat[0][idx].p[B];
        }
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
            rgba_t ci = cell_i[idx];
            rgba_t cp = cell_p[idx];
            double dri = tr - ci.p[R], dgi = tg - ci.p[G], dbi = tb - ci.p[B];
            double drp = tr - cp.p[R], dgp = tg - cp.p[G], dbp = tb - cp.p[B];
            double dist_ink = dri * dri + dgi * dgi + dbi * dbi;
            double dist_paper = drp * drp + dgp * dgp + dbp * dbp;
            rgba_t chosen;
            double er, eg, eb;
            if (dist_ink < dist_paper) {
                chosen = ci;
                mask_out[idx] = 1;
                er = dri; eg = dgi; eb = dbi;
            } else {
                chosen = cp;
                mask_out[idx] = 0;
                er = drp; eg = dgp; eb = dbp;
            }
            if (preview)
                preview[idx] = chosen;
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
    free(cell_i);
    free(cell_p);
    return 0;
}

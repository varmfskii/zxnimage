#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int dither_palette_impl(const rgb_t *img, const rgba_t *pal, int n,
                               const retro_dither_options_t *opt,
                               uint8_t *indices_out, rgb_t *preview_out)
{
    int w, h;
    int u = 0;
    rgba_t uniq_rgb[256];
    double uniq_space[256 * 3];
    int first_idx[256];
    double *src_space = NULL;
    double *thr = NULL;
    unsigned char *tokens = NULL;
    rgba_t *preview = NULL;
    if (!img || !img->dat || !pal || n <= 0 || n > 256 || !indices_out || !validate_options(opt))
        return -1;
    w = img->x;
    h = img->y;
    if (w <= 0 || h <= 0 || (size_t)w > SIZE_MAX / (size_t)h)
        return -1;
    /* dedupe palette keeping first original index */
    for (int i = 0; i < n; i++) {
        int dup = -1;
        for (int k = 0; k < u; k++)
            if (uniq_rgb[k].p[R] == pal[i].p[R] && uniq_rgb[k].p[G] == pal[i].p[G] && uniq_rgb[k].p[B] == pal[i].p[B]) {
                dup = k; break;
            }
        if (dup < 0) {
            uniq_rgb[u] = pal[i];
            first_idx[u] = i;
            u++;
        }
    }
    if (preview_out) {
        *preview_out = retro_image_alloc(w, h);
        if (!preview_out->dat) return -1;
        preview = preview_out->dat[0];
    }
    size_t total = (size_t)w * (size_t)h;
    src_space = malloc(total * 3 * sizeof(*src_space));
    if (!src_space) goto fail;
    for (size_t i = 0; i < total; i++)
        rgb_to_mix(img->dat[0][i], opt->linear, src_space + i * 3);
    for (int i = 0; i < u; i++)
        rgb_to_mix(uniq_rgb[i], opt->linear, uniq_space + (size_t)i * 3);

    int family = algo_family(opt->algorithm);
    if (family == 0) {
        for (size_t i = 0; i < total; i++) {
            int bi = nearest_in_space(src_space + i * 3, uniq_space, u);
            int orig = first_idx[bi];
            indices_out[i] = (uint8_t)orig;
            if (preview) preview[i] = pal[orig];
        }
    } else if (family == 1) {
        thr = malloc(total * sizeof(*thr));
        if (!thr) goto fail;
        if (retro_threshold_map(opt->algorithm, w, h, opt->seed, opt->strength, thr) != 0)
            goto fail;
        int k = opt->pair_candidates < u ? opt->pair_candidates : u;
        int nn[256];
        double nd[256];
        for (size_t i = 0; i < total; i++) {
            const double *v = src_space + i * 3;
            int cnt = 0;
            for (int ci = 0; ci < u; ci++) {
                const double *p = uniq_space + (size_t)ci * 3;
                double dr = v[0] - p[0], dg = v[1] - p[1], db = v[2] - p[2];
                double d = dr * dr + dg * dg + db * db;
                int pos;
                if (cnt < k) {
                    pos = cnt++;
                } else if (d < nd[k - 1]) {
                    pos = k - 1;
                } else {
                    continue;
                }
                while (pos > 0 && (d < nd[pos - 1] || (d == nd[pos - 1] && ci < nn[pos - 1]))) {
                    nd[pos] = nd[pos - 1];
                    nn[pos] = nn[pos - 1];
                    pos--;
                }
                nd[pos] = d;
                nn[pos] = ci;
            }
            int best_a = nn[0], best_b = nn[0];
            double best_t = 0.0;
            double best_cost = nd[0];
            for (int ai = 0; ai < k; ai++) {
                const double *pa = uniq_space + (size_t)nn[ai] * 3;
                for (int bi = ai + 1; bi < k; bi++) {
                    const double *pb = uniq_space + (size_t)nn[bi] * 3;
                    double ab[3] = {pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2]};
                    double ab2 = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2];
                    double va[3] = {v[0] - pa[0], v[1] - pa[1], v[2] - pa[2]};
                    double dot = va[0] * ab[0] + va[1] * ab[1] + va[2] * ab[2];
                    double t = ab2 > 0.0 ? clampd(dot / ab2, 0.0, 1.0) : 0.0;
                    double rx = va[0] - t * ab[0];
                    double ry = va[1] - t * ab[1];
                    double rz = va[2] - t * ab[2];
                    double resid = rx * rx + ry * ry + rz * rz;
                    double cost = resid + opt->pair_beta * t * (1.0 - t) * ab2;
                    if (cost < best_cost) {
                        best_cost = cost;
                        best_a = nn[ai];
                        best_b = nn[bi];
                        best_t = t;
                    }
                }
            }
            int pick_b = best_t > thr[i];
            int orig = first_idx[pick_b ? best_b : best_a];
            indices_out[i] = (uint8_t)orig;
            if (preview) preview[i] = pal[orig];
        }
    } else {
        pick_palette_ctx_t pctx = {uniq_space, u};
        tokens = malloc(total);
        if (!tokens) goto fail;
        if (strcmp(opt->algorithm, "riemersma") == 0) {
            if (run_riemersma(w, h, total, src_space, opt, pick_palette, &pctx, tokens) != 0)
                goto fail;
        } else {
            const nkernel_t *ker = find_kernel(opt->algorithm);
            if (!ker) goto fail;
            if (run_diffusion(w, h, src_space, opt, ker, pick_palette, &pctx, tokens) != 0)
                goto fail;
        }
        for (size_t i = 0; i < total; i++) {
            int orig = first_idx[tokens[i]];
            indices_out[i] = (uint8_t)orig;
            if (preview) preview[i] = pal[orig];
        }
    }
    free(src_space);
    free(thr);
    free(tokens);
    return 0;

fail:
    free(src_space);
    free(thr);
    free(tokens);
    if (preview_out)
        retro_image_free(preview_out);
    return -1;
}

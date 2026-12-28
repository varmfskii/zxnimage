#include "zxn_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int dither_pairs_impl(const zxn_image_t *img, const zxn_rgb_t *ink_rgb,
                             const zxn_rgb_t *paper_rgb, const zxn_dither_options_t *opt,
                             uint8_t *mask_out, zxn_image_t *preview_out)
{
    int w, h;
    size_t total;
    double *src_space = NULL, *ci_space = NULL, *cp_space = NULL;
    unsigned char *tok = NULL;
    zxn_rgb_t *preview = NULL;
    if (!img || !img->px || !ink_rgb || !paper_rgb || !mask_out || !validate_options(opt))
        return -1;
    w = img->w;
    h = img->h;
    if (w <= 0 || h <= 0 || (size_t)w > SIZE_MAX / (size_t)h)
        return -1;
    total = (size_t)w * (size_t)h;
    src_space = malloc(total * 3 * sizeof(double));
    ci_space = malloc(total * 3 * sizeof(double));
    cp_space = malloc(total * 3 * sizeof(double));
    if (!src_space || !ci_space || !cp_space) goto fail;
    for (size_t i = 0; i < total; i++) {
        rgb_to_mix(img->px[i], opt->linear, src_space + i * 3);
        rgb_to_mix(ink_rgb[i], opt->linear, ci_space + i * 3);
        rgb_to_mix(paper_rgb[i], opt->linear, cp_space + i * 3);
    }
    if (preview_out) {
        *preview_out = zxn_image_alloc(w, h);
        if (!preview_out->px) goto fail;
        preview = preview_out->px;
    }
    int family = algo_family(opt->algorithm);
    if (family == 0 || family == 1) {
        double *thr = NULL;
        if (family == 1) {
            thr = malloc(total * sizeof(*thr));
            if (!thr) goto fail;
            if (zxn_threshold_map(opt->algorithm, w, h, opt->seed, opt->strength, thr) != 0) {
                free(thr); goto fail;
            }
        }
        for (size_t i = 0; i < total; i++) {
            const double *s = src_space + i * 3;
            const double *ci = ci_space + i * 3;
            const double *cp = cp_space + i * 3;
            double ax = ci[0] - cp[0], ay = ci[1] - cp[1], az = ci[2] - cp[2];
            double denom = ax * ax + ay * ay + az * az;
            double t = 0.0;
            if (denom > 0.0)
                t = ((s[0] - cp[0]) * ax + (s[1] - cp[1]) * ay + (s[2] - cp[2]) * az) / denom;
            double th = family == 0 ? 0.5 : thr[i];
            int m = clampd(t, 0.0, 1.0) > th;
            if (denom <= 0.0) m = 0;
            mask_out[i] = (uint8_t)m;
            if (preview) preview[i] = m ? ink_rgb[i] : paper_rgb[i];
        }
        free(thr);
    } else {
        pick_pair_ctx_t pctx = {ci_space, cp_space};
        tok = malloc(total);
        if (!tok) goto fail;
        if (strcmp(opt->algorithm, "riemersma") == 0) {
            if (run_riemersma(w, h, total, src_space, opt, pick_pair, &pctx, tok) != 0)
                goto fail;
        } else {
            const nkernel_t *ker = find_kernel(opt->algorithm);
            if (!ker) goto fail;
            if (run_diffusion(w, h, src_space, opt, ker, pick_pair, &pctx, tok) != 0)
                goto fail;
        }
        for (size_t i = 0; i < total; i++) {
            const double *ci = ci_space + i * 3;
            const double *cp = cp_space + i * 3;
            double ax = ci[0] - cp[0], ay = ci[1] - cp[1], az = ci[2] - cp[2];
            double denom = ax * ax + ay * ay + az * az;
            int m = tok[i] && denom > 0.0;
            mask_out[i] = (uint8_t)m;
            if (preview) preview[i] = m ? ink_rgb[i] : paper_rgb[i];
        }
    }
    free(src_space);
    free(ci_space);
    free(cp_space);
    free(tok);
    return 0;

fail:
    free(src_space);
    free(ci_space);
    free(cp_space);
    free(tok);
    if (preview_out)
        zxn_image_free(preview_out);
    return -1;
}

#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int zxn_choose_palette(const rgb_t *img, const zxn_palette_options_t *opt_in,
                       zxn_palette_result_t *out)
{
    zxn_palette_options_t defopt;
    const zxn_palette_options_t *opt = opt_in;
    const char *method;
    if (!out)
        return -1;
    memset(out, 0, sizeof(*out));
    if (!opt) {
        zxn_palette_options_default(&defopt);
        opt = &defopt;
    }
    if (!img || !img->dat || img->x <= 0 || img->y <= 0)
        return -1;
    method = zxn_palette_resolve_method(opt);
    if (!method)
        return -1;
    snprintf(out->method, sizeof(out->method), "%s", method);

    if (opt->ulanext_mask == 0) {
        rgba_t pal[ZXN_MAX_PALETTE_COLORS];
        int pn = 0;
        const char *d = zxn_dither_canonical(opt->dither);
        if (strcmp(method, "grid") == 0) {
            rgba_t grid[ZXN_MAX_GRID];
            int g = zxn_grid_size(opt->bits);
            zxn_make_grid(opt->bits, grid);
            for (int i = 1; i < g; i++) {
                rgba_t cur = grid[i];
                int j = i;
                while (j > 0 && zxn_luma(grid[j - 1]) > zxn_luma(cur)) {
                    grid[j] = grid[j - 1];
                    j--;
                }
                grid[j] = cur;
            }
            pn = g < opt->size ? g : opt->size;
            for (int i = 0; i < pn; i++) pal[i] = grid[i];
            snprintf(out->note, sizeof(out->note),
                     "requested size covers the whole colour grid; returning the grid");
        } else if (strcmp(method, "legacy") == 0) {
            int n = 0;
            if (strcmp(d, "none") == 0) {
                if (zxn_build_nodither_palette(img, opt->size, pal, &n) != 0)
                    return -1;
            } else if (opt->size > 8) {
                if (zxn_build_corner_mediancut_palette(img, opt->size, pal, &n) != 0)
                    return -1;
            } else {
                if (zxn_build_indexed_palette(img, opt->size, pal, &n) != 0)
                    return -1;
            }
            if (opt->bits == 8) {
                for (int i = 0; i < n; i++)
                    pal[i] = zxn_quantize_8bit(pal[i]);
            }
            pn = n;
        } else if (strcmp(method, "kmeans") == 0) {
            double power = opt->weight_power > 0.0 ? opt->weight_power : 1.0;
            if (zxn_build_kmeans_palette(img, opt->size, opt->bits, opt->metric,
                                         power, opt->seed, pal, &pn) != 0)
                return -1;
        } else if (strcmp(method, "cube") == 0) {
            double power = opt->weight_power > 0.0 ? opt->weight_power :
                           (opt->size <= 32 ? 0.5 : 1.0);
            if (zxn_build_cube_palette(img, opt->size, opt->bits, opt->metric,
                                       power, opt->seed, pal, &pn) != 0)
                return -1;
        } else {
            return -1;
        }
        if (pn > opt->size) pn = opt->size;
        pad_palette(pal, &pn, opt->size, out->note);
        out->palette = new_pal(pn);
        if (!out->palette.dat)
            return -1;
        memcpy(out->palette.dat, pal, sizeof(rgba_t) * (size_t)pn);
        out->palette.l = pn;
        return 0;
    }
    return zxn_choose_banks_impl(img, opt, method, out);
}

#include "retro_internal.h"
#include <stdio.h>
#include <string.h>

int choose_palette(const rgb_t *img, const retro_palette_options_t *opt_in,
                         retro_palette_result_t *out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "choose_palette(img=%p, opt_in=%p, out=%p)\n",
                (const void *)img,
                (const void *)opt_in,
                (const void *)out);
    retro_palette_options_t defopt;
    const retro_palette_options_t *opt = opt_in;
    const char *method;
    rgba_t pal[RETRO_MAX_PALETTE_COLORS];
    int pn = 0;
    if (!out)
        return -1;
    memset(out, 0, sizeof(*out));
    if (!opt) {
        palette_options_default(&defopt);
        opt = &defopt;
    }
    if (!img || !img->dat || img->x <= 0 || img->y <= 0)
        return -1;
    method = palette_resolve_method(opt);
    if (!method)
        return -1;
    snprintf(out->method, sizeof(out->method), "%s", method);
    if (get_verbose() >= 1)
        fprintf(stderr, "choose_palette: method=%s, size=%d, bits=%d, metric=%d\n",
                method, opt->size, opt->bits, (int)opt->metric);

    if (strcmp(method, "grid") == 0) {
        rgba_t grid[RETRO_MAX_GRID];
        int g = zxn_grid_size(opt->bits);
        zxn_make_grid(opt->bits, grid);
        for (int i = 1; i < g; i++) {
            rgba_t cur = grid[i];
            int j = i;
            while (j > 0 && luma(grid[j - 1]) > luma(cur)) {
                grid[j] = grid[j - 1];
                j--;
            }
            grid[j] = cur;
        }
        pn = g < opt->size ? g : opt->size;
        for (int i = 0; i < pn; i++)
            pal[i] = grid[i];
        snprintf(out->note, sizeof(out->note),
                 "requested size covers the whole colour grid; returning the grid");
    } else if (strcmp(method, "kmeans") == 0) {
        double power = opt->weight_power > 0.0 ? opt->weight_power : 1.0;
        if (build_kmeans_palette(img, opt->size, opt->bits, opt->metric,
                                       power, opt->seed, pal, &pn) != 0)
            return -1;
    } else if (strcmp(method, "cube") == 0) {
        double power = opt->weight_power > 0.0 ? opt->weight_power :
                       (opt->size <= 32 ? 0.5 : 1.0);
        if (build_cube_palette(img, opt->size, opt->bits, opt->metric,
                                     power, opt->seed, pal, &pn) != 0)
            return -1;
    } else {
        return -1;
    }
    if (pn > opt->size)
        pn = opt->size;
    pad_palette(pal, &pn, opt->size, out->note);
    out->palette = new_pal(pn);
    if (!out->palette.dat)
        return -1;
    memcpy(out->palette.dat, pal, sizeof(rgba_t) * (size_t)pn);
    out->palette.l = pn;
    if (get_verbose() >= 1 && out->note[0])
        fprintf(stderr, "choose_palette: note: %s\n", out->note);
    return 0;
}

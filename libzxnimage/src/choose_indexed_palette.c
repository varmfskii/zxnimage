#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

int choose_indexed_palette(const rgb_t *img, const conv_cfg_t *cfg,
                                  int size, const ext_pal_t *ext,
                                  rgba_t *pal) {
    if (ext->n > 0) {
        for (int i = 0; i < size; i++)
            pal[i] = quant_for_bits(ext->pal[i % ext->n], cfg);
        return 0;
    }
    zxn_palette_options_t popt;
    zxn_palette_options_default(&popt);
    popt.size = size;
    popt.mode = "scr";
    popt.bits = cfg->x9bit ? 9 : 8;
    popt.dither = zxn_dither_canonical(cfg->dither_name);
    popt.method = cfg->pal_method;
    popt.metric = cfg->pal_metric;
    popt.weight_power = cfg->pal_weight_power;
    popt.seed = cfg->pal_seed;
    zxn_palette_result_t res;
    memset(&res, 0, sizeof(res));
    if (zxn_choose_palette(img, &popt, &res) != 0)
        return -1;
    int rn = res.palette.l;
    for (int i = 0; i < size; i++)
        pal[i] = i < rn ? res.palette.dat[i] : (rgba_t){.p = {0, 0, 0, 255}};
    zxn_palette_result_free(&res);
    return 0;
}

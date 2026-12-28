#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

int setup_dither(const conv_cfg_t *cfg, const char *canon,
                        zxn_dither_options_t *dopt) {
    int use_new = cfg->dither_engine == 2 ||
                  (cfg->dither_engine == 0 && !zxn_dither_is_legacy(canon));
    if (use_new) {
        if (zxn_dither_options_init(dopt, canon) != 0)
            return -1;
        dopt->linear = cfg->dither_gamma ? 0 : 1;
        dopt->strength = cfg->dither_strength;
        if (cfg->dither_clamp_set) {
            dopt->error_clamp = cfg->dither_clamp;
        } else if (cfg->err_clamp_set) {
            double ec = (double)cfg->err_clamp / 255.0;
            dopt->error_clamp = ec > 0.0 ? ec : 0.3;
        }
        dopt->seed = cfg->dither_seed;
        return 1;
    }
    return 0;
}

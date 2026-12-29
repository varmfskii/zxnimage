#include "conv_internal.h"
#include <getopt.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void init_defaults(conv_cfg_t *cfg, const conv_cmd_t *cmd) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->fmt = cmd->fmt;
    cfg->decode = cmd->decode;
    cfg->sl2_res = 0;
    cfg->pal_append = 1;
    cfg->nxi_pal_prefix = 1;
    cfg->bayer_size = 4;
    cfg->err_clamp = 128;
    cfg->dither_strength = 1.0;
    cfg->pal_method = ZXN_METHOD_AUTO;
    cfg->ulanext_method = ZXN_METHOD_AUTO;
    cfg->pal_metric = ZXN_METRIC_OKLAB;
    cfg->pal_beta = 0.25;
    cfg->pal_bank_weight_power = 1.0;
    cfg->pal_pixel_iters = 6;
    cfg->pal_exhaustive_paper = 1;
    cfg->pal_paper_shortlist = 16;
    cfg->pal_assign = 1;
    snprintf(cfg->dither_name, sizeof(cfg->dither_name), "bayer");
    cfg->prog = cmd->name;
#ifdef DEBUG
    cfg->verbose = 1;
#endif
}

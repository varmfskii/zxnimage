#ifndef ZXNCONV_H
#define ZXNCONV_H

#include "../libzxnimage/zxnimage.h"
#include "palette_io.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

enum {
    FMT_AUTO = -1,
    FMT_SCR = 0,
    FMT_SHC,
    FMT_SHR,
    FMT_MLT,
    FMT_MC,
    FMT_NXI,
    FMT_SL2,
    FMT_SLR,
    FMT_RAD
};

typedef struct {
    int fmt;
    int decode;             /* 0 = PPM to screen, 1 = screen to PPM */
    int sl2_res;            /* 0 = 256x192, 1 = 320x256, 2 = 640x256 */
    int pal_append;         /* sl2/slr/rad palette suffix */
    int nxi_pal_prefix;     /* nxi palette prefix */

    char *img_in_path;
    char *img_out_path;
    char *pal_in_path;
    char *pal_out_path;
    char *preview_path;

    uint32_t ulanext : 1;
    uint32_t ulaplus : 1;
    uint32_t x9bit : 1;
    uint32_t perceptual : 1;
    unsigned ink_colors;
    unsigned pap_colors;

    unsigned bayer_size;
    unsigned err_clamp;
    int err_clamp_set;

    char dither_name[24];
    int dither_engine;
    int dither_gamma;
    double dither_strength;
    double dither_clamp;
    int dither_clamp_set;
    unsigned dither_seed;

    zxn_method_t pal_method;
    zxn_method_t ulanext_method;
    zxn_metric_t pal_metric;
    double pal_beta;
    double pal_weight_power;
    double pal_bank_weight_power;
    double pal_bank_min_share;
    unsigned pal_seed;
    int pal_pixel_iters;
    int pal_exhaustive_paper;
    int pal_paper_shortlist;
    int pal_assign;

    const char *prog;
    uint8_t verbose;
} conv_cfg_t;

/* cli.c */
int parse_args(int argc, char **argv, conv_cfg_t *cfg);
int parse_args_cmd(int argc, char **argv, conv_cfg_t *cfg,
                   const char *name, int fmt, int decode);
void print_usage(FILE *fp);
const char *format_name(int fmt);
int format_from_name(const char *name);

/* encode.c */
int conv_encode(const zxn_image_t *src, const conv_cfg_t *cfg,
                uint8_t **out, size_t *out_len,
                zxn_rgb_t *pal_out, int *pal_n);

/* decode.c */
int conv_decode(const uint8_t *data, size_t len, const conv_cfg_t *cfg,
                zxn_image_t *img_out, zxn_rgb_t *pal_out, int *pal_n);

/* zxnconv.c */
int zxnconv_run(conv_cfg_t *cfg);

/* palette helpers for decode */
int conv_decode_palette(const uint8_t *pal_bytes, size_t pal_len,
                        int n_colors, zxn_rgb_t *out, int *out_n);
int conv_load_external_palette(const char *path, zxn_rgb_t *out, int *out_n);

#endif /* ZXNCONV_H */

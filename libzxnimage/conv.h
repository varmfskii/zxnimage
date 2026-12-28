/*
 * libzxnimage screen converter support.
 *
 * Shared engine used by the ppmtoscr/scrtoppm style commands: option
 * parsing, encoding a PPM image to a screen format, decoding a screen file
 * back to a PPM image, and palette file I/O. Each command is a separate
 * program that selects its own format, direction and allowed options.
 */
#ifndef ZXN_CONV_H
#define ZXN_CONV_H

#include "zxnimage.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef enum {
    FMT_SCR = 0,
    FMT_SHC,
    FMT_SHR,
    FMT_MLT,
    FMT_MC,
    FMT_NXI,
    FMT_SL2,
    FMT_SLR,
    FMT_RAD
} conv_format_t;

/* Extra option groups a command can accept, in addition to the common
 * options (-o, -p, -P, -8, -9, --pal-bits, -v, -V, -h). */
#define CONV_OPT_ENCODE     0x0001u /* encode-only options: -I, dither, palette build */
#define CONV_OPT_ULA        0x0002u /* -U, -u, -i, -a, --ulanext-method */
#define CONV_OPT_SL2_RES    0x0004u /* -2, -3, -6 Layer 2 resolution */
#define CONV_OPT_PAL_APPEND 0x0008u /* --no-pal-append otherwise */
#define CONV_OPT_NXI_PREFIX 0x0010u /* --no-nxi-pal-prefix otherwise */

typedef struct {
    const char *name;       /* command name, e.g. "ppmtoscr" */
    int fmt;                /* conv_format_t value */
    int decode;             /* 0 = PPM to screen, 1 = screen to PPM */
    unsigned options;       /* CONV_OPT_* groups */
    const char *summary;    /* one-line description for --help */
} conv_cmd_t;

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

/* conv_cli.c */
int conv_parse_args(int argc, char **argv, conv_cfg_t *cfg,
                    const conv_cmd_t *cmd);
const char *conv_format_name(int fmt);

/* conv_encode.c */
int conv_encode(const zxn_image_t *src, const conv_cfg_t *cfg,
                uint8_t **out, size_t *out_len,
                zxn_rgb_t *pal_out, int *pal_n);

/* conv_decode.c */
int conv_decode(const uint8_t *data, size_t len, const conv_cfg_t *cfg,
                zxn_image_t *img_out, zxn_rgb_t *pal_out, int *pal_n);

/* conv_run.c */
int conv_run(conv_cfg_t *cfg);

/* conv_palette_io.c */
int conv_palette_load(const char *path, zxn_rgb_t *out, int max, int *out_n);

/* palette helpers for decode */
int conv_decode_palette(const uint8_t *pal_bytes, size_t pal_len,
                        int n_colors, zxn_rgb_t *out, int *out_n);
int conv_load_external_palette(const char *path, zxn_rgb_t *out, int *out_n);

#endif /* ZXN_CONV_H */

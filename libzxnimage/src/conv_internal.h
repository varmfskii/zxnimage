/*
 * Internal declarations for the screen converter engine. Split functions in
 * this module include this header; commands use the public conv.h API.
 */
#ifndef ZXN_CONV_INTERNAL_H
#define ZXN_CONV_INTERNAL_H

#include "conv.h"

typedef struct {
    zxn_rgb_t pal[ZXN_MAX_PALETTE_COLORS];
    int n;
    zxn_rgb_t ink[ZXN_MAX_ULA_ENTRIES];
    zxn_rgb_t paper[128];
    int ink_n, paper_n;
    uint8_t ext[600];
    size_t ext_len;
} pal_sel_t;

typedef struct {
    zxn_rgb_t pal[ZXN_MAX_PALETTE_COLORS];
    int n;
} ext_pal_t;

extern const uint8_t exp3_levels[8];
extern const char *g_prog;


/* module function prototypes */
void print_usage(FILE *fp, const conv_cmd_t *cmd);
void print_help(FILE *fp, const conv_cmd_t *cmd);
void print_version(const conv_cmd_t *cmd);
int reject_option(const conv_cmd_t *cmd, const char *opt);
int set_dither(conv_cfg_t *cfg, const char *arg);
int parse_simple_method(const char *arg, zxn_method_t *out);
int parse_ulanext_method(const char *arg, zxn_method_t *out);
int parse_metric(const char *arg, zxn_metric_t *out);
int parse_double_arg(const char *name, const char *arg, double *out);
void init_defaults(conv_cfg_t *cfg, const conv_cmd_t *cmd);
zxn_rgb_t decode_8bit(uint8_t b);
zxn_rgb_t decode_ulaplus(uint8_t b);
void default_256_palette(zxn_rgb_t *pal);
int apply_external_or_palette(const conv_cfg_t *cfg, const uint8_t *data,
                                     size_t len, int n_colors, zxn_rgb_t *pal,
                                     int *pal_n);
zxn_rgb_t classic_ink(uint8_t attr, const zxn_rgb_t pal[16]);
zxn_rgb_t classic_paper(uint8_t attr, const zxn_rgb_t pal[16]);
int decode_attr_format(const uint8_t *data, size_t len,
                              const conv_cfg_t *cfg, zxn_image_t *img_out,
                              zxn_rgb_t *pal_out, int *pal_n);
int decode_shr(const uint8_t *data, size_t len, const conv_cfg_t *cfg,
                      zxn_image_t *img_out, zxn_rgb_t *pal_out, int *pal_n);
int decode_indexed_payload(const uint8_t *payload, size_t payload_len,
                                  int w, int h, int nibble,
                                  const zxn_rgb_t *pal, int pal_n,
                                  zxn_image_t *img_out);
int decode_next(const uint8_t *data, size_t len, const conv_cfg_t *cfg,
                       zxn_image_t *img_out, zxn_rgb_t *pal_out, int *pal_n);
int prep_image(const zxn_image_t *src, int w, int h, int aw, int ah,
                      zxn_image_t *out);
int setup_dither(const conv_cfg_t *cfg, const char *canon,
                        zxn_dither_options_t *dopt);
zxn_rgb_t quant_for_bits(zxn_rgb_t c, const conv_cfg_t *cfg);
int prepare_attr_palette(const zxn_image_t *img, const conv_cfg_t *cfg,
                                int mode_8x1, const ext_pal_t *ext,
                                pal_sel_t *sel, zxn_attr_ctx_t *ctx,
                                const char *mode_name);
int choose_indexed_palette(const zxn_image_t *img, const conv_cfg_t *cfg,
                                  int size, const ext_pal_t *ext,
                                  zxn_rgb_t *pal);
void save_preview(const conv_cfg_t *cfg, zxn_image_t *preview,
                         int *preview_live, int *rc);
int encode_attributes(const zxn_image_t *img, const conv_cfg_t *cfg,
                             const ext_pal_t *ext, const char *canon,
                             int use_new, const zxn_dither_options_t *dopt,
                             uint8_t **out, size_t *out_len,
                             zxn_rgb_t *pal_out, int *pal_n);
int encode_shr(const zxn_image_t *img, const conv_cfg_t *cfg,
                      const ext_pal_t *ext, const char *canon,
                      int use_new, const zxn_dither_options_t *dopt,
                      uint8_t **out, size_t *out_len,
                      zxn_rgb_t *pal_out, int *pal_n);
int encode_indexed(const zxn_image_t *img, const conv_cfg_t *cfg,
                          const ext_pal_t *ext, const char *canon,
                          int use_new, const zxn_dither_options_t *dopt,
                          uint8_t **out, size_t *out_len,
                          zxn_rgb_t *pal_out, int *pal_n);
int parse_text_palette(const uint8_t *buf, size_t len, zxn_rgb_t *out,
			      int max, int *out_n);
int all_bytes_at_most(const uint8_t *buf, size_t len, size_t stride,
			     uint8_t max_value);
int all_bytes_equal(const uint8_t *buf, size_t len, size_t stride,
			   uint8_t value);
int load_binary_palette(const uint8_t *buf, size_t len, zxn_rgb_t *out,
			       int max, int *out_n);
int is_text(const uint8_t *buf, size_t len);
int read_all(const char *path, uint8_t **out, size_t *out_len);
int write_all(const char *path, const uint8_t *data, size_t len);
int write_ppm(const char *path, const zxn_image_t *img);
int write_palette(const char *path, const zxn_rgb_t *pal, int pal_n,
                         int bits);

#endif /* ZXN_CONV_INTERNAL_H */


/*
 * Internal declarations for the screen converter engine. Split functions in
 * this module include this header; commands use the public conv.h API.
 */
#ifndef ZXN_CONV_INTERNAL_H
#define ZXN_CONV_INTERNAL_H

#include "conv.h"

typedef struct {
    rgba_t pal[ZXN_MAX_PALETTE_COLORS];
    int n;
    rgba_t ink[ZXN_MAX_ULA_ENTRIES];
    rgba_t paper[128];
    int ink_n, paper_n;
    uint8_t ext[600];
    size_t ext_len;
} pal_sel_t;

typedef struct {
    rgba_t pal[ZXN_MAX_PALETTE_COLORS];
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
rgba_t decode_8bit(uint8_t b);
rgba_t decode_ulaplus(uint8_t b);
void default_256_palette(rgba_t *pal);
int apply_external_or_palette(const conv_cfg_t *cfg, const uint8_t *data,
                                     size_t len, int n_colors, rgba_t *pal,
                                     int *pal_n);
rgba_t classic_ink(uint8_t attr, const rgba_t pal[16]);
rgba_t classic_paper(uint8_t attr, const rgba_t pal[16]);
int decode_attr_format(const uint8_t *data, size_t len,
                              const conv_cfg_t *cfg, rgb_t *img_out,
                              rgba_t *pal_out, int *pal_n);
int decode_shr(const uint8_t *data, size_t len, const conv_cfg_t *cfg,
                      rgb_t *img_out, rgba_t *pal_out, int *pal_n);
int decode_indexed_payload(const uint8_t *payload, size_t payload_len,
                                  int w, int h, int nibble,
                                  const rgba_t *pal, int pal_n,
                                  rgb_t *img_out);
int decode_next(const uint8_t *data, size_t len, const conv_cfg_t *cfg,
                       rgb_t *img_out, rgba_t *pal_out, int *pal_n);
int prep_image(const rgb_t *src, int w, int h, int aw, int ah,
                      rgb_t *out);
int setup_dither(const conv_cfg_t *cfg, const char *canon,
                        zxn_dither_options_t *dopt);
rgba_t quant_for_bits(rgba_t c, const conv_cfg_t *cfg);
int prepare_attr_palette(const rgb_t *img, const conv_cfg_t *cfg,
                                int mode_8x1, const ext_pal_t *ext,
                                pal_sel_t *sel, zxn_attr_ctx_t *ctx,
                                const char *mode_name);
int choose_indexed_palette(const rgb_t *img, const conv_cfg_t *cfg,
                                  int size, const ext_pal_t *ext,
                                  rgba_t *pal);
void save_preview(const conv_cfg_t *cfg, rgb_t *preview,
                         int *preview_live, int *rc);
int encode_attributes(const rgb_t *img, const conv_cfg_t *cfg,
                             const ext_pal_t *ext, const char *canon,
                             int use_new, const zxn_dither_options_t *dopt,
                             uint8_t **out, size_t *out_len,
                             rgba_t *pal_out, int *pal_n);
int encode_shr(const rgb_t *img, const conv_cfg_t *cfg,
                      const ext_pal_t *ext, const char *canon,
                      int use_new, const zxn_dither_options_t *dopt,
                      uint8_t **out, size_t *out_len,
                      rgba_t *pal_out, int *pal_n);
int encode_indexed(const rgb_t *img, const conv_cfg_t *cfg,
                          const ext_pal_t *ext, const char *canon,
                          int use_new, const zxn_dither_options_t *dopt,
                          uint8_t **out, size_t *out_len,
                          rgba_t *pal_out, int *pal_n);
int parse_text_palette(const uint8_t *buf, size_t len, rgba_t *out,
			      int max, int *out_n);
int all_bytes_at_most(const uint8_t *buf, size_t len, size_t stride,
			     uint8_t max_value);
int all_bytes_equal(const uint8_t *buf, size_t len, size_t stride,
			   uint8_t value);
int load_binary_palette(const uint8_t *buf, size_t len, rgba_t *out,
			       int max, int *out_n);
int is_text(const uint8_t *buf, size_t len);
int read_all(const char *path, uint8_t **out, size_t *out_len);
int write_all(const char *path, const uint8_t *data, size_t len);
int write_ppm(const char *path, const rgb_t *img);
int write_palette(const char *path, const rgba_t *pal, int pal_n,
                         int bits);

#endif /* ZXN_CONV_INTERNAL_H */


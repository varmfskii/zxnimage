/*
 * libzxnimage - C implementation of the algorithms used by the Python
 * zxnext_converter (zxnext_gfx) package.
 *
 * Covers colour quantization, palette selection (legacy median-cut plus
 * k-means / cube / grid methods), ULANext ink/paper bank solvers, ULAplus,
 * attribute selection, the legacy dithers and the newer dithering engine,
 * screen packing and palette serialization.
 */
#ifndef ZXNIMAGE_H
#define ZXNIMAGE_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ZXN_MAX_PALETTE_COLORS 257
#define ZXN_MAX_ULA_ENTRIES 256

typedef struct {
    uint8_t r, g, b;
} zxn_rgb_t;

typedef struct {
    int w, h;
    zxn_rgb_t *px;
} zxn_image_t;

/* ------------------------------------------------------------------ colour */

typedef struct {
    uint8_t r, g, b;
} zxn_rgb8_t;

zxn_rgb_t zxn_quantize_9bit(zxn_rgb_t c);
zxn_rgb_t zxn_quantize_8bit(zxn_rgb_t c);
uint8_t zxn_rgb_to_8bit_byte(zxn_rgb_t c);
uint8_t zxn_rgb_to_ulaplus_byte(zxn_rgb_t c);
void zxn_rgb_to_9bit_bytes(zxn_rgb_t c, uint8_t *byte0, uint8_t *byte1);
zxn_rgb_t zxn_9bit_bytes_to_rgb(uint8_t byte0, uint8_t byte1);
zxn_rgb_t zxn_8bit_byte_to_rgb(uint8_t value);
int zxn_luma(zxn_rgb_t c);

/* Resolve a ULANext mask from an ink or paper colour count (-1 = not given).
 * Returns 0 on success, -1 on invalid input. */
int zxn_resolve_ulanext_mask(int ink_colors, int paper_colors, uint8_t *mask);
/* Tier sizes for a ULANext mask. Returns 0 on success, -1 if unknown mask. */
int zxn_ulanext_tier(uint8_t mask, int *n_ink, int *n_paper);

/* ----------------------------------------------------------- dither names */

/* Canonical name for an algorithm name or alias, or NULL if unknown. */
const char *zxn_dither_canonical(const char *name);
/* Non-zero if the name is one of the original four legacy dithers. */
int zxn_dither_is_legacy(const char *name);
/* 0 = none, 1 = two-color (threshold), 2 = multicolor (error diffusion). */
int zxn_dither_classify(const char *name);

/* ------------------------------------------------------------ image utils */

zxn_image_t zxn_image_alloc(int w, int h);
void zxn_image_free(zxn_image_t *img);
int zxn_image_load_ppm(const char *path, zxn_image_t *out);
int zxn_image_save_ppm(const char *path, const zxn_image_t *img);
int zxn_image_crop_aspect(const zxn_image_t *src, int target_w, int target_h,
                          zxn_image_t *out);
int zxn_image_resize(const zxn_image_t *src, int w, int h, zxn_image_t *out);

/* -------------------------------------------------------- classic palette */

/* Build the 16-colour ULA/TS2068 palette. */
void zxn_classic_16_palette(zxn_rgb_t out[16], zxn_rgb_t bright_black);

/* ------------------------------------------------------- palette chooser */

typedef enum {
    ZXN_METHOD_AUTO = 0,
    ZXN_METHOD_LEGACY,
    ZXN_METHOD_KMEANS,
    ZXN_METHOD_CUBE,
    ZXN_METHOD_GRID,
    ZXN_METHOD_PAIR,
    ZXN_METHOD_PIXEL,
    ZXN_METHOD_INDEPENDENT,
    ZXN_METHOD_PAPER
} zxn_method_t;

typedef enum {
    ZXN_METRIC_OKLAB = 0,
    ZXN_METRIC_LINEAR,
    ZXN_METRIC_RGB
} zxn_metric_t;

typedef struct {
    /* What to build */
    int size;                /* simple palette: 2..256 (default 16) */
    int ulanext_mask;        /* 0 = simple palette, else tier e.g. 0x0F */
    const char *mode;        /* "scr" (8x8 cells) or "shc"/"mlt"/"mc" (8x1); default "scr" */
    int bits;                /* colour grid: 8 or 9 (default 9) */
    const char *dither;      /* any algorithm name or alias (default "bayer") */

    /* How to build it */
    zxn_method_t method;     /* default ZXN_METHOD_AUTO */
    zxn_metric_t metric;     /* default ZXN_METRIC_OKLAB */
    double beta;             /* banks: dither-noise weight (default 0.25) */
    double weight_power;     /* <= 0 means method default */
    unsigned seed;
    int pixel_iters;         /* banks/pixel alternation passes (default 6) */
    int exhaustive_paper;    /* banks/paper: try every paper (default 1) */
    int paper_shortlist;     /* banks/paper shortlist (default 16) */
    int assign;              /* banks: also choose attributes (default 1) */

    /* Experimental, pair method only (neutral defaults) */
    double bank_weight_power;/* default 1.0 */
    double bank_min_share;   /* default 0.0 */
} zxn_palette_options_t;

void zxn_palette_options_default(zxn_palette_options_t *opt);

typedef struct {
    char method[16];
    int palette_n;
    zxn_rgb_t palette[ZXN_MAX_PALETTE_COLORS];
    int ink_n, paper_n;
    zxn_rgb_t ink_bank[ZXN_MAX_ULA_ENTRIES];
    zxn_rgb_t paper_bank[128];
    int attr_rows, attr_cols;
    uint8_t *attributes;     /* malloc'd, attr_rows * attr_cols, or NULL */
    double cost;
    int has_cost;
    char note[160];
} zxn_palette_result_t;

/* Validate options and resolve the technique that will run.
 * Returns a static method name ("grid", "kmeans", "cube", "legacy",
 * "pair", "pixel", "independent", "paper") or NULL if the options are invalid. */
const char *zxn_palette_resolve_method(const zxn_palette_options_t *opt);

/* Returns 0 on success, -1 on error (invalid options, allocation, size). */
int zxn_choose_palette(const zxn_image_t *img, const zxn_palette_options_t *opt,
                       zxn_palette_result_t *out);
void zxn_palette_result_free(zxn_palette_result_t *r);

/* Simple-palette builders also available directly (sizes in colours). */
int zxn_build_indexed_palette(const zxn_image_t *img, int size, zxn_rgb_t *out, int *out_n);
int zxn_build_nodither_palette(const zxn_image_t *img, int size, zxn_rgb_t *out, int *out_n);
int zxn_build_corner_mediancut_palette(const zxn_image_t *img, int size, zxn_rgb_t *out, int *out_n);
int zxn_build_kmeans_palette(const zxn_image_t *img, int size, int bits,
                             zxn_metric_t metric, double weight_power,
                             unsigned seed, zxn_rgb_t *out, int *out_n);
int zxn_build_cube_palette(const zxn_image_t *img, int size, int bits,
                           zxn_metric_t metric, double weight_power,
                           unsigned seed, zxn_rgb_t *out, int *out_n);

/* ---------------------------------------------------------- attributes */

typedef struct {
    int ulanext;
    int ulaplus;
    uint8_t mask;
    zxn_rgb_t palette_16[16];
    zxn_rgb_t ulaplus_palette_64[64];
    const zxn_rgb_t *ink_bank;
    int ink_n;
    const zxn_rgb_t *paper_bank;
    int paper_n;
} zxn_attr_ctx_t;

/* Initialise a classic (non-ULANext, non-ULAplus) context: classic 16 palette
 * with bright black (0,0,0), no banks. */
void zxn_attr_ctx_init(zxn_attr_ctx_t *ctx);
void zxn_attr_ctx_init_bright(zxn_attr_ctx_t *ctx, zxn_rgb_t bright_black);

void zxn_decode_attribute_colors(uint8_t attr_byte, const zxn_attr_ctx_t *ctx,
                                 zxn_rgb_t *ink, zxn_rgb_t *paper);

/* Choose an attribute grid for a 256x192 image.
 * mode_8x1 == 0: 24x32 grid (8x8 cells); != 0: 192x32 grid (8x1 cells).
 * attrs_out must have 24*32 or 192*32 bytes.
 * Returns rows written (24 or 192), or -1 on error. */
int zxn_choose_attributes(const zxn_image_t *img, const zxn_attr_ctx_t *ctx,
                          int mode_8x1, uint8_t *attrs_out);
/* Expand 24x32 or 192x32 attributes to the 192x32 scanline grid. */
int zxn_expand_attributes_to_scanlines(const uint8_t *attrs, int rows,
                                       int mode_8x1, uint8_t *out_192x32);

/* Best unconstrained two-colour pair per cell (paper, ink, error, weight). */
typedef struct {
    zxn_rgb_t paper, ink;
    double error;
    int weight;
} zxn_pair_t;
int zxn_find_unconstrained_best_pairs(const zxn_image_t *helper_9bit, int mode_8x1,
                                      zxn_pair_t *out);
/* Best two colours for a 512x192 SHR image. Returns hires attr byte. */
uint8_t zxn_choose_shr_two_colors(const zxn_image_t *img, const zxn_attr_ctx_t *ctx,
                                  zxn_rgb_t *c_paper, zxn_rgb_t *c_ink);

/* ------------------------------------------------------- legacy dithering */

/* All legacy functions take mode "none", "bayer", "floyd-steinberg" or
 * "atkinson" (aliases accepted) and error_clamp in 0..255 units.
 * preview_out may be NULL. */
int zxn_legacy_dither_indexed(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                              const char *mode, double error_clamp,
                              uint8_t *indices_out, zxn_image_t *preview_out);
int zxn_legacy_dither_nibble(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                             const char *mode, double error_clamp,
                             uint8_t *packed_out, uint8_t *nibbles_out,
                             zxn_image_t *preview_out);
int zxn_legacy_dither_shr(const zxn_image_t *img, zxn_rgb_t c_paper, zxn_rgb_t c_ink,
                          const char *mode, double error_clamp,
                          uint8_t *bitmap_out, zxn_image_t *preview_out);
int zxn_legacy_dither_ordered_bayer(const zxn_image_t *img,
                                    const uint8_t *attr_scanlines_192x32,
                                    const zxn_attr_ctx_t *ctx, int use_bayer,
                                    uint8_t *bitmap_grid_out, zxn_image_t *preview_out);
int zxn_legacy_dither_error_diffusion(const zxn_image_t *img,
                                      const uint8_t *attr_scanlines_192x32,
                                      const zxn_attr_ctx_t *ctx, const char *kernel,
                                      double error_clamp,
                                      uint8_t *bitmap_grid_out, zxn_image_t *preview_out);

/* ------------------------------------------------------ new dither engine */

typedef struct {
    char algorithm[24];      /* canonical algorithm, "bayer" becomes "bayer8" */
    int linear;              /* mix in linear light (default 1) */
    int serpentine;          /* alternate scan direction (default 1) */
    double strength;         /* 0..2, default 1.0 */
    double error_clamp;      /* mixing-space error clamp, default 0.3 */
    double pair_beta;        /* palette ordered pair penalty, default 0.25 */
    int pair_candidates;     /* default 12 */
    uint32_t seed;
} zxn_dither_options_t;

int zxn_dither_options_init(zxn_dither_options_t *opt, const char *algorithm);
void zxn_dither_options_default(zxn_dither_options_t *opt);

/* Threshold maps */
int zxn_bayer_matrix(int n, int *out);              /* n*n, n power of two */
void zxn_halftone4_ranks(int out[16]);
int zxn_blue_noise_ranks(int n, double sigma, uint32_t seed, int *out); /* n*n */
/* Fills out (w*h) with thresholds in (0,1). Returns 0/-1. */
int zxn_threshold_map(const char *algorithm, int w, int h, uint32_t seed,
                      double strength, double *out);

/* Palette context: indices_out receives indices into the palette as given
 * (first occurrence for duplicate colours). */
int zxn_dither_palette(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                       const zxn_dither_options_t *opt,
                       uint8_t *indices_out, zxn_image_t *preview_out);
/* Pair context: ink and paper are per-pixel arrays (w*h); mask_out is 1 where
 * the ink colour is selected. */
int zxn_dither_pairs(const zxn_image_t *img, const zxn_rgb_t *ink,
                     const zxn_rgb_t *paper, const zxn_dither_options_t *opt,
                     uint8_t *mask_out, zxn_image_t *preview_out);

/* Drop-in adapters */
int zxn_dither_indexed_8bit(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                            const zxn_dither_options_t *opt,
                            uint8_t *indices_out, zxn_image_t *preview_out);
int zxn_dither_nibble_packed(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                             const zxn_dither_options_t *opt,
                             uint8_t *packed_out, uint8_t *nibble_grid_out,
                             zxn_image_t *preview_out);
int zxn_dither_shr_two_color(const zxn_image_t *img, zxn_rgb_t c_paper,
                             zxn_rgb_t c_ink, const zxn_dither_options_t *opt,
                             uint8_t *linear_bitmap_out, zxn_image_t *preview_out);
int zxn_dither_attribute_cells(const zxn_image_t *img,
                               const uint8_t *attr_scanlines_192x32,
                               const zxn_attr_ctx_t *ctx,
                               const zxn_dither_options_t *opt,
                               uint8_t *bitmap_grid_out, zxn_image_t *preview_out);

/* ------------------------------------------------------------- packing */

int zxn_pack_zx_screen(const uint8_t *bitmap_grid, const uint8_t *attr_grid,
                       uint8_t *out);                       /* 6912 bytes */
int zxn_pack_shc_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows,
                        uint8_t *out);                      /* 12288 bytes */
int zxn_pack_mlt_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows,
                        uint8_t *out);                      /* 12288 bytes */
int zxn_pack_mc_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows,
                       uint8_t *out);                       /* 12288 bytes */
int zxn_pack_shr_screen(const uint8_t *linear_bitmap, uint8_t *out); /* 12288 */
int zxn_pack_sl2_320x256_linear(const uint8_t *indices, uint8_t *out); /* 81920 */
int zxn_pack_sl2_640x256_linear(const uint8_t *nibble_grid, uint8_t *out); /* 81920 */
int zxn_pack_nibbles(const uint8_t *nibble_grid, int w, int h, uint8_t *out);

int zxn_encode_palette_bytes(const zxn_rgb_t *pal, int n, int bits,
                             uint8_t *out, size_t *out_len);
int zxn_build_ulanext_extension(uint8_t mask, const zxn_rgb_t *ink_bank, int ink_n,
                                const zxn_rgb_t *paper_bank, int paper_n,
                                int bits, uint8_t *out, size_t *out_len);
int zxn_build_ulaplus_extension(const zxn_rgb_t pal64[64], uint8_t out[64]);

/* ------------------------------------------- libzxntools compatibility API */

#define ZXNV 0x030000
#define ZXND "20261228"
#define R 0
#define G 1
#define B 2
#define A 3
#define PAL3TO8(X) ((((int)(X)) * 510 + 7) / 14)
#define PAL8TO3(X) ((((int)(X)) * 14 + 255) / 510)
#define ULACOLOURS \
    { 0xff000000, 0xffb60000, 0xff0000b6, 0xffb600b6, \
      0xff00b600, 0xffb6b600, 0xff00b6b6, 0xffb6b6b6, \
      0xff000000, 0xffff0000, 0xff0000ff, 0xffff00ff, \
      0xff00ff00, 0xffffff00, 0xff00ffff, 0xffffffff }

typedef union rgba_t {
    uint32_t rgba;
    uint8_t p[4];
} rgba_t;

typedef struct rgb_t {
    int gray;
    union {
        rgba_t **dat;
        uint8_t **gdat;
    };
    int x, y;
} rgb_t;

typedef struct pal_t {
    rgba_t *dat;
    int l;
} pal_t;

typedef struct ixed_t {
    uint8_t **dat;
    pal_t pal;
    int x, y;
} ixed_t;

typedef struct bm_t {
    uint8_t **dat;
    int x, y;
} bm_t;

struct pam;

bm_t new_bm(int x, int y);
bm_t readbm(struct pam *in);
int col_dist(rgba_t a, rgba_t b);
int col_distg(uint8_t a, rgba_t b);
int get_verbose(void);
int libzxntoolsver(int print);
ixed_t new_ixed(int x, int y, int d);
ixed_t readixed(struct pam *in, pal_t pal);
ixed_t rgb2index(rgb_t rgb, pal_t pal);
pal_t new_pal(int d);
pal_t palette(int n);
pal_t readpal(int len, FILE *palfile);
rgb_t decimate(rgb_t in, int xoff, int yoff, int xstep, int ystep);
rgb_t new_rgb(int x, int y, int gray);
rgb_t readrgb(struct pam *in);
uint32_t plus3dos(uint8_t *buf);
void free_bm(bm_t i);
void free_ixed(ixed_t i);
void free_pal(pal_t p);
void free_rgb(rgb_t r);
void nextpal(pal_t pal, FILE *out);
void set_verbose(int v);
void showpal(pal_t pal, FILE *out);
void writeixed(ixed_t v, int gray, FILE *out);
void writebm(bm_t bm, FILE *out);
void writepal(pal_t pal, FILE *out);
void writezxn(ixed_t ixed, int width, int height, int depth, int swap, FILE *out);
void writergb(rgb_t v, FILE *out);
int palix(rgba_t color, pal_t pal);
int palixg(uint8_t gray, pal_t pal);

#ifdef __cplusplus
}
#endif

#endif /* ZXNIMAGE_H */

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

/* libzxntools pixel type, macros and palette values */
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

/* One RGBA pixel, or the same bytes packed in a 32-bit word. */
typedef union rgba_t {
    uint32_t rgba;
    uint8_t p[4];
} rgba_t;

/* Image with one pointer per row. gray != 0 selects gdat (8-bit pixels);
 * otherwise dat holds rgba_t rows. x and y are the width and height. */
typedef struct rgb_t {
    int gray;
    union {
        rgba_t **dat;
        uint8_t **gdat;
    };
    int x, y;
} rgb_t;

/* Palette with l entries in dat. */
typedef struct pal_t {
    rgba_t *dat;
    int l;
} pal_t;

/* Indexed image with one palette index per pixel in dat, plus its palette. */
typedef struct ixed_t {
    uint8_t **dat;
    pal_t pal;
    int x, y;
} ixed_t;

/* Bitmap with packed rows in dat. x and y are the width and height. */
typedef struct bm_t {
    uint8_t **dat;
    int x, y;
} bm_t;

/* ------------------------------------------------------------------ colour */

/* Small unpacked 8-bit RGB triple. */
typedef struct {
    uint8_t r, g, b;
} zxn_rgb8_t;

/* Snap a colour to the 9-bit (3:3:3) grid. Alpha becomes 255. */
rgba_t zxn_quantize_9bit(rgba_t c);
/* Snap a colour to the 8-bit (3:3:2) grid. Alpha becomes 255. */
rgba_t zxn_quantize_8bit(rgba_t c);
/* Pack RGB as an 8-bit RRRGGGBB colour byte. */
uint8_t zxn_rgb_to_8bit_byte(rgba_t c);
/* Pack RGB as a ULAplus GGGRRRBB colour byte. */
uint8_t zxn_rgb_to_ulaplus_byte(rgba_t c);
/* Encode RGB as two 9-bit colour bytes. Either output pointer may be NULL. */
void zxn_rgb_to_9bit_bytes(rgba_t c, uint8_t *byte0, uint8_t *byte1);
/* Decode two 9-bit colour bytes to RGB. Alpha is 255. */
rgba_t zxn_9bit_bytes_to_rgb(uint8_t byte0, uint8_t byte1);
/* Decode an 8-bit RRRGGGBB byte to RGB. Alpha is 255. */
rgba_t zxn_8bit_byte_to_rgb(uint8_t value);
/* Return weighted brightness 299*R + 587*G + 114*B. */
int zxn_luma(rgba_t c);

/* Resolve a ULANext mask from an ink or paper colour count (-1 = not given).
 * Returns 0 on success, -1 on invalid input. With neither count it gives 0x0F. */
int zxn_resolve_ulanext_mask(int ink_colors, int paper_colors, uint8_t *mask);
/* Tier sizes for a ULANext mask. Either output pointer may be NULL.
 * Returns 0 on success, -1 if unknown mask. */
int zxn_ulanext_tier(uint8_t mask, int *n_ink, int *n_paper);

/* ----------------------------------------------------------- dither names */

/* Canonical name for an algorithm name or alias, or NULL if unknown. */
const char *zxn_dither_canonical(const char *name);
/* Non-zero if the name is one of the original four legacy dithers. */
int zxn_dither_is_legacy(const char *name);
/* 0 = none, 1 = two-color (threshold), 2 = multicolor (error diffusion),
 * -1 = unknown name. */
int zxn_dither_classify(const char *name);

/* ------------------------------------------------------------ image utils */

/* Allocate a zeroed image with alpha set to 255. Returns x = y = 0 and
 * dat = NULL on error. */
rgb_t zxn_image_alloc(int w, int h);
/* Free an image and clear the rgb_t to zero. */
void zxn_image_free(rgb_t *img);
/* Load a P3 or P6 PPM file. Alpha becomes 255. Returns 0 on success, -1 on
 * error; on error *out is not changed. */
int zxn_image_load_ppm(const char *path, rgb_t *out);
/* Save an image as a binary P6 PPM file. Returns 0 on success, -1 on error. */
int zxn_image_save_ppm(const char *path, const rgb_t *img);
/* Center-crop src to the target aspect ratio and allocate out.
 * Returns 0 on success, -1 on error. */
int zxn_image_crop_aspect(const rgb_t *src, int target_w, int target_h,
                          rgb_t *out);
/* Resize src to w by h with bilinear sampling and allocate out.
 * Returns 0 on success, -1 on error. */
int zxn_image_resize(const rgb_t *src, int w, int h, rgb_t *out);

/* -------------------------------------------------------- classic palette */

/* Build the 16-colour ULA/TS2068 palette. out[8] becomes bright_black. */
void zxn_classic_16_palette(rgba_t out[16], rgba_t bright_black);

/* ------------------------------------------------------- palette chooser */

/* Palette or bank building method. AUTO selects a method from the options. */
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

/* Colour distance metric. */
typedef enum {
    ZXN_METRIC_OKLAB = 0,
    ZXN_METRIC_LINEAR,
    ZXN_METRIC_RGB
} zxn_metric_t;

/* Options for zxn_choose_palette. Zero fields select the method defaults. */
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

/* Fill opt with the default options. Does nothing if opt is NULL. */
void zxn_palette_options_default(zxn_palette_options_t *opt);

/* Result of zxn_choose_palette. Call zxn_palette_result_free when done. */
typedef struct {
    char method[16];         /* method that ran */
    pal_t palette;           /* simple palette colours */
    pal_t ink_bank;          /* ULANext ink bank colours */
    pal_t paper_bank;        /* ULANext paper bank colours */
    int attr_rows, attr_cols;
    uint8_t *attributes;     /* malloc'd, attr_rows * attr_cols, or NULL */
    double cost;             /* solver cost when has_cost != 0 */
    int has_cost;
    char note[160];          /* optional message, e.g. padding note */
} zxn_palette_result_t;

/* Validate options and resolve the technique that will run.
 * Returns a static method name ("grid", "kmeans", "cube", "legacy",
 * "pair", "pixel", "independent", "paper") or NULL if the options are invalid. */
const char *zxn_palette_resolve_method(const zxn_palette_options_t *opt);

/* Choose a simple palette or ULANext banks for img. opt may be NULL for
 * defaults. Returns 0 on success, -1 on error (invalid options, allocation,
 * size). On success call zxn_palette_result_free to release the result. */
int zxn_choose_palette(const rgb_t *img, const zxn_palette_options_t *opt,
                       zxn_palette_result_t *out);
/* Free the palettes and attributes in r and clear the result to zero. */
void zxn_palette_result_free(zxn_palette_result_t *r);

/* Simple-palette builders also available directly (sizes in colours).
 * out receives *out_n colours; out_n is at least 2 and at most the requested
 * size. Each returns 0 on success, -1 on error. */
/* Legacy indexed palette: most frequent distinct image colours. */
int zxn_build_indexed_palette(const rgb_t *img, int size, rgba_t *out, int *out_n);
/* Legacy no-dither palette: median cut over image colours. */
int zxn_build_nodither_palette(const rgb_t *img, int size, rgba_t *out, int *out_n);
/* Legacy corner median-cut palette. */
int zxn_build_corner_mediancut_palette(const rgb_t *img, int size, rgba_t *out, int *out_n);
/* K-means palette on the 8-bit or 9-bit colour grid. weight_power <= 0 uses
 * the method default. Returns 0 on success, -1 on error. */
int zxn_build_kmeans_palette(const rgb_t *img, int size, int bits,
                             zxn_metric_t metric, double weight_power,
                             unsigned seed, rgba_t *out, int *out_n);
/* Cube palette on the 8-bit or 9-bit colour grid. weight_power <= 0 uses the
 * method default. Returns 0 on success, -1 on error. */
int zxn_build_cube_palette(const rgb_t *img, int size, int bits,
                           zxn_metric_t metric, double weight_power,
                           unsigned seed, rgba_t *out, int *out_n);

/* ---------------------------------------------------------- attributes */

/* Attribute decoding context. palettes 16 and 64 are owned; ink_bank and
 * paper_bank point to borrowed bank arrays. */
typedef struct {
    int ulanext;             /* non-zero for ULANext banks */
    int ulaplus;             /* non-zero for ULAplus */
    uint8_t mask;            /* ULANext mask when ulanext != 0 */
    pal_t palette_16;        /* owned classic 16-colour palette */
    pal_t ulaplus_palette_64;/* owned ULAplus 64-colour palette */
    pal_t ink_bank;          /* borrowed bank colours */
    pal_t paper_bank;        /* borrowed bank colours */
} zxn_attr_ctx_t;

/* Initialise a classic (non-ULANext, non-ULAplus) context: classic 16 palette
 * with bright black (0,0,0), no banks. Returns 0 on success, -1 on error.
 * Call zxn_attr_ctx_free when done; it frees the owned palettes but not the
 * borrowed bank pointers. */
int zxn_attr_ctx_init(zxn_attr_ctx_t *ctx);
/* Initialise a classic context with a custom bright black colour.
 * Returns 0 on success, -1 on error. */
int zxn_attr_ctx_init_bright(zxn_attr_ctx_t *ctx, rgba_t bright_black);
/* Free the owned palettes and clear ctx to zero. Borrowed banks are not freed. */
void zxn_attr_ctx_free(zxn_attr_ctx_t *ctx);

/* Decode an attribute byte to ink and paper colours. Either output pointer
 * may be NULL. Unknown or missing banks fall back to black. */
void zxn_decode_attribute_colors(uint8_t attr_byte, const zxn_attr_ctx_t *ctx,
                                 rgba_t *ink, rgba_t *paper);

/* Choose an attribute grid for a 256x192 image.
 * mode_8x1 == 0: 24x32 grid (8x8 cells); != 0: 192x32 grid (8x1 cells).
 * attrs_out must have 24*32 or 192*32 bytes.
 * Returns rows written (24 or 192), or -1 on error. */
int zxn_choose_attributes(const rgb_t *img, const zxn_attr_ctx_t *ctx,
                          int mode_8x1, uint8_t *attrs_out);
/* Expand 24x32 or 192x32 attributes to the 192x32 scanline grid.
 * Returns 0 on success, -1 on error. */
int zxn_expand_attributes_to_scanlines(const uint8_t *attrs, int rows,
                                       int mode_8x1, uint8_t *out_192x32);

/* Best unconstrained two-colour pair per cell: paper, ink, error, weight. */
typedef struct {
    rgba_t paper, ink;
    double error;
    int weight;
} zxn_pair_t;
/* Find the best pair for each cell of a 256x192 9-bit helper image.
 * out receives 24*32 (8x8 cells) or 192*32 (8x1 cells) entries.
 * Returns 0 on success, -1 on error. */
int zxn_find_unconstrained_best_pairs(const rgb_t *helper_9bit, int mode_8x1,
                                      zxn_pair_t *out);
/* Best two colours for a 512x192 SHR image. Writes c_paper and c_ink and
 * returns the hires attr byte (0x38 on error). */
uint8_t zxn_choose_shr_two_colors(const rgb_t *img, const zxn_attr_ctx_t *ctx,
                                  rgba_t *c_paper, rgba_t *c_ink);

/* ------------------------------------------------------- legacy dithering */

/* All legacy functions take mode "none", "bayer", "floyd-steinberg" or
 * "atkinson" (aliases accepted) and error_clamp in 0..255 units.
 * preview_out may be NULL. Each returns 0 on success, -1 on error. */
/* Dither to palette indices: indices_out receives w*h indices. */
int zxn_legacy_dither_indexed(const rgb_t *img, const rgba_t *pal, int n,
                              const char *mode, double error_clamp,
                              uint8_t *indices_out, rgb_t *preview_out);
/* Dither to nibbles: packed_out receives high-nibble-first bytes ((w/2)*h)
 * and nibbles_out receives w*h indices. */
int zxn_legacy_dither_nibble(const rgb_t *img, const rgba_t *pal, int n,
                             const char *mode, double error_clamp,
                             uint8_t *packed_out, uint8_t *nibbles_out,
                             rgb_t *preview_out);
/* Dither a two-colour image to a linear bitmap: bitmap_out receives one bit
 * per pixel, row-major ((w/8)*h bytes; width must be a multiple of 8). */
int zxn_legacy_dither_shr(const rgb_t *img, rgba_t c_paper, rgba_t c_ink,
                          const char *mode, double error_clamp,
                          uint8_t *bitmap_out, rgb_t *preview_out);
/* Ordered or two-colour dither using 192x32 scanline attributes.
 * bitmap_grid_out receives 24*32*8 bytes (one byte per cell row). */
int zxn_legacy_dither_ordered_bayer(const rgb_t *img,
                                    const uint8_t *attr_scanlines_192x32,
                                    const zxn_attr_ctx_t *ctx, int use_bayer,
                                    uint8_t *bitmap_grid_out, rgb_t *preview_out);
/* Error-diffusion dither using 192x32 scanline attributes.
 * bitmap_grid_out receives 24*32*8 bytes (one byte per cell row). */
int zxn_legacy_dither_error_diffusion(const rgb_t *img,
                                      const uint8_t *attr_scanlines_192x32,
                                      const zxn_attr_ctx_t *ctx, const char *kernel,
                                      double error_clamp,
                                      uint8_t *bitmap_grid_out, rgb_t *preview_out);

/* ------------------------------------------------------ new dither engine */

/* Options for the newer dithering engine. Call zxn_dither_options_init or
 * zxn_dither_options_default before use. */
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

/* Fill opt with defaults and the canonical form of algorithm.
 * Returns 0 on success, -1 on NULL opt or unknown algorithm. */
int zxn_dither_options_init(zxn_dither_options_t *opt, const char *algorithm);
/* Fill opt with default options ("floyd-steinberg"). Does nothing if NULL. */
void zxn_dither_options_default(zxn_dither_options_t *opt);

/* Threshold maps */
/* Fill out with an n by n Bayer matrix of ranks 0..n*n-1 in row-major order.
 * n must be a power of two. Returns 0 on success, -1 on error. */
int zxn_bayer_matrix(int n, int *out);
/* Fill out with the 4x4 halftone ranks 0..15. */
void zxn_halftone4_ranks(int out[16]);
/* Fill out with an n by n blue-noise rank matrix 0..n*n-1. sigma > 0 controls
 * the kernel width; seed controls the random start. Returns 0 on success,
 * -1 on error. */
int zxn_blue_noise_ranks(int n, double sigma, uint32_t seed, int *out);
/* Fill out (w*h) with thresholds in (0,1) from a dither algorithm name.
 * Returns 0 on success, -1 on error. */
int zxn_threshold_map(const char *algorithm, int w, int h, uint32_t seed,
                      double strength, double *out);

/* Palette context: indices_out receives w*h indices into the palette as given
 * (first occurrence for duplicate colours). preview_out may be NULL.
 * Returns 0 on success, -1 on error. */
int zxn_dither_palette(const rgb_t *img, const rgba_t *pal, int n,
                       const zxn_dither_options_t *opt,
                       uint8_t *indices_out, rgb_t *preview_out);
/* Pair context: ink and paper are per-pixel arrays (w*h); mask_out receives
 * w*h bytes set to 1 where the ink colour is selected. preview_out may be
 * NULL. Returns 0 on success, -1 on error. */
int zxn_dither_pairs(const rgb_t *img, const rgba_t *ink,
                     const rgba_t *paper, const zxn_dither_options_t *opt,
                     uint8_t *mask_out, rgb_t *preview_out);

/* Drop-in adapters. Each returns 0 on success, -1 on error; preview_out may
 * be NULL. */
/* Dither to 8-bit indices: indices_out receives w*h indices. */
int zxn_dither_indexed_8bit(const rgb_t *img, const rgba_t *pal, int n,
                            const zxn_dither_options_t *opt,
                            uint8_t *indices_out, rgb_t *preview_out);
/* Dither to nibbles: packed_out receives (w/2)*h high-nibble-first bytes and
 * nibble_grid_out receives w*h indices. */
int zxn_dither_nibble_packed(const rgb_t *img, const rgba_t *pal, int n,
                             const zxn_dither_options_t *opt,
                             uint8_t *packed_out, uint8_t *nibble_grid_out,
                             rgb_t *preview_out);
/* Dither to a two-colour SHR linear bitmap: linear_bitmap_out receives one
 * bit per pixel, row-major ((w/8)*h bytes). */
int zxn_dither_shr_two_color(const rgb_t *img, rgba_t c_paper,
                             rgba_t c_ink, const zxn_dither_options_t *opt,
                             uint8_t *linear_bitmap_out, rgb_t *preview_out);
/* Dither attribute cells using 192x32 scanline attributes.
 * bitmap_grid_out receives 24*32*8 bytes (one byte per cell row). */
int zxn_dither_attribute_cells(const rgb_t *img,
                               const uint8_t *attr_scanlines_192x32,
                               const zxn_attr_ctx_t *ctx,
                               const zxn_dither_options_t *opt,
                               uint8_t *bitmap_grid_out, rgb_t *preview_out);

/* ------------------------------------------------------------- packing */

/* Pack a ZX Spectrum screen: bitmap_grid is 24*32*8 cell bytes, attr_grid is
 * 24*32 attributes. out receives 6912 bytes. Returns 0/-1. */
int zxn_pack_zx_screen(const uint8_t *bitmap_grid, const uint8_t *attr_grid,
                       uint8_t *out);
/* Pack an SHC screen: bitmap_grid is 24*32*8 cell bytes, attr_rows is 192*32
 * scanline attributes. out receives 12288 bytes. Returns 0/-1. */
int zxn_pack_shc_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows,
                        uint8_t *out);
/* Pack an MLT screen: bitmap_grid is 24*32*8 cell bytes, attr_rows is 192*32
 * scanline attributes. out receives 12288 bytes. Returns 0/-1. */
int zxn_pack_mlt_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows,
                        uint8_t *out);
/* Pack an MC screen: bitmap_grid is 24*32*8 cell bytes, attr_rows is 192*32
 * scanline attributes. out receives 12288 bytes. Returns 0/-1. */
int zxn_pack_mc_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows,
                       uint8_t *out);
/* Pack a 512x192 SHR linear bitmap. linear_bitmap is 512*192/8 = 12288 bytes;
 * out receives 12288 bytes. Returns 0/-1. */
int zxn_pack_shr_screen(const uint8_t *linear_bitmap, uint8_t *out);
/* Convert 320x256 row-major indices to the column-major Layer 2 layout.
 * out receives 320*256 = 81920 bytes. Returns 0/-1. */
int zxn_pack_sl2_320x256_linear(const uint8_t *indices, uint8_t *out);
/* Pack a 640x256 4-bit nibble grid to column-pair Layer 2 bytes.
 * out receives 640*256/2 = 81920 bytes. Returns 0/-1. */
int zxn_pack_sl2_640x256_linear(const uint8_t *nibble_grid, uint8_t *out);
/* Pack a row-major nibble grid (w*h values 0..15, w even) into high-nibble-
 * first bytes. out receives (w/2)*h bytes. Returns 0/-1. */
int zxn_pack_nibbles(const uint8_t *nibble_grid, int w, int h, uint8_t *out);

/* Encode n palette colours as 8-bit bytes (n bytes) or 9-bit byte pairs
 * (2*n bytes). bits must be 8 or 9 and n must be 1..ZXN_MAX_PALETTE_COLORS.
 * out_len may be NULL. Returns 0 on success, -1 on error. */
int zxn_encode_palette_bytes(const rgba_t *pal, int n, int bits,
                             uint8_t *out, size_t *out_len);
/* Build a ULANext palette extension: mask byte, ink bank entries, then paper
 * bank entries (for mask 0xFF only one 8-bit paper byte). bits is 8 or 9.
 * out_len may be NULL. Returns 0 on success, -1 on error. */
int zxn_build_ulanext_extension(uint8_t mask, const rgba_t *ink_bank, int ink_n,
                                const rgba_t *paper_bank, int paper_n,
                                int bits, uint8_t *out, size_t *out_len);
/* Encode a 64-colour ULAplus palette to 64 palette bytes. Returns 0/-1. */
int zxn_build_ulaplus_extension(const rgba_t pal64[64], uint8_t out[64]);

/* ------------------------------------------- libzxntools compatibility API */

#define ZXNV 0x030000
#define ZXND "20261228"

struct pam;

/* Allocate a bitmap of x by y pixels with packed rows. Returns zeroed
 * bm_t on failure. */
bm_t new_bm(int x, int y);
/* Read a PBM bitmap from an open PAM stream. Returns zeroed bm_t on error. */
bm_t readbm(struct pam *in);
/* Squared RGB distance between two colours. */
int col_dist(rgba_t a, rgba_t b);
/* Weighted distance between a gray byte and a colour. */
int col_distg(uint8_t a, rgba_t b);
/* Return the legacy verbose level. */
int get_verbose(void);
/* Return the library version number. Print it to stderr when print != 0. */
int libzxntoolsver(int print);
/* Allocate an indexed image of x by y pixels with a d-entry palette.
 * Returns zeroed ixed_t on failure. */
ixed_t new_ixed(int x, int y, int d);
/* Read an image from an open PAM stream and map it to pal. Returns zeroed
 * ixed_t on error. */
ixed_t readixed(struct pam *in, pal_t pal);
/* Map an RGB image to palette indices and copy pal into the result.
 * Returns zeroed ixed_t on error. */
ixed_t rgb2index(rgb_t rgb, pal_t pal);
/* Allocate a palette of d entries. Returns dat = NULL and l = 0 on failure. */
pal_t new_pal(int d);
/* Build a standard palette: n = 1 (2 colours), 2 (4 colours), 4 (16 ULA
 * colours) or 8 (256 colours). Unsupported n returns an empty palette. */
pal_t palette(int n);
/* Read len rgba_t entries from palfile. Returns an empty palette on short
 * read or error. */
pal_t readpal(int len, FILE *palfile);
/* Subsample an image starting at xoff, yoff with steps xstep, ystep. */
rgb_t decimate(rgb_t in, int xoff, int yoff, int xstep, int ystep);
/* Allocate an image of x by y pixels. gray != 0 allocates 8-bit grayscale
 * pixels; gray == 0 allocates rgba_t pixels. Returns zeroed fields on error. */
rgb_t new_rgb(int x, int y, int gray);
/* Read an RGB or grayscale image from an open PAM stream. Returns zeroed
 * rgb_t on error. */
rgb_t readrgb(struct pam *in);
/* Check a PLUS3DOS header and checksum. Returns the payload size, or 0 if the
 * header is not valid. */
uint32_t plus3dos(uint8_t *buf);
/* Free a bitmap. */
void free_bm(bm_t i);
/* Free an indexed image and its palette. */
void free_ixed(ixed_t i);
/* Free a palette allocation. */
void free_pal(pal_t p);
/* Free an RGB or grayscale image allocation. */
void free_rgb(rgb_t r);
/* Write up to 256 palette entries as 9-bit Next palette bytes. */
void nextpal(pal_t pal, FILE *out);
/* Set the legacy verbose level. */
void set_verbose(int v);
/* Print palette entries to out. */
void showpal(pal_t pal, FILE *out);
/* Write an indexed image as PGM (gray != 0) or PPM (gray == 0). */
void writeixed(ixed_t v, int gray, FILE *out);
/* Write a bitmap as a P4 PBM file. */
void writebm(bm_t bm, FILE *out);
/* Write pal.l raw rgba_t entries to out. */
void writepal(pal_t pal, FILE *out);
/* Write raw indexed bytes at width by height and depth bits per pixel.
 * swap != 0 swaps the pixel order within each byte. */
void writezxn(ixed_t ixed, int width, int height, int depth, int swap, FILE *out);
/* Write an image as a P5 PGM (gray != 0) or P6 PPM (gray == 0). */
void writergb(rgb_t v, FILE *out);
/* Return the index of the nearest palette colour to color. */
int palix(rgba_t color, pal_t pal);
/* Return the index of the nearest palette colour to a gray byte. */
int palixg(uint8_t gray, pal_t pal);

#ifdef __cplusplus
}
#endif

#endif /* ZXNIMAGE_H */

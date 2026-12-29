/*
 * libzxnimage - ZX Spectrum Next image library.
 *
 * Covers the zxnext_converter algorithms and the ZX-specific parts of the old
 * libzxntools API: ULAplus, ULANext, attribute selection, Next palette
 * encoding, screen packing and the screen converter engine. Generic image,
 * palette and dithering support comes from libretroimage.
 */
#ifndef ZXNIMAGE_H
#define ZXNIMAGE_H

#include "retroimage.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ZXN_MAX_PALETTE_COLORS RETRO_MAX_PALETTE_COLORS
#define ZXN_MAX_ULA_ENTRIES 256

/* Library version. ZXNV and ZXND are the compatibility names. The data and
 * functions report the version of the loaded library at run time. */
#define ZXNV 0x030000
#define ZXND "20261228"
#define ZXNIMAGE_VERSION ZXNV
#define ZXNIMAGE_VERSION_MAJOR 3
#define ZXNIMAGE_VERSION_MINOR 0
#define ZXNIMAGE_VERSION_PATCH 0
#define ZXNIMAGE_VERSION_STRING "3.00.00"
#define ZXNIMAGE_DATE ZXND

typedef retro_version_t zxn_version_t;
extern const retro_version_t zxn_image_version;
const retro_version_t *zxn_version_info(void);
int libzxnimagever(int print);

/* ZX ULA/TS2068 palette initializer */
#define ULACOLOURS \
    { 0xff000000, 0xffb60000, 0xff0000b6, 0xffb600b6, \
      0xff00b600, 0xffb6b600, 0xff00b6b6, 0xffb6b6b6, \
      0xff000000, 0xffff0000, 0xff0000ff, 0xffff00ff, \
      0xff00ff00, 0xffffff00, 0xff00ffff, 0xffffffff }

/* Compatibility names for the generic types and values. */
typedef retro_rgb8_t zxn_rgb8_t;
typedef retro_metric_t zxn_metric_t;
#define ZXN_METRIC_OKLAB RETRO_METRIC_OKLAB
#define ZXN_METRIC_LINEAR RETRO_METRIC_LINEAR
#define ZXN_METRIC_RGB RETRO_METRIC_RGB
typedef retro_dither_options_t zxn_dither_options_t;

/* ------------------------------------------------------------------ colour */

/* Pack RGB as a ULAplus GGGRRRBB colour byte. */
uint8_t rgb_to_ulaplus_byte(rgba_t c);

/* Resolve a ULANext mask from an ink or paper colour count (-1 = not given).
 * Returns 0 on success, -1 on invalid input. With neither count it gives 0x0F. */
int resolve_ulanext_mask(int ink_colors, int paper_colors, uint8_t *mask);
/* Tier sizes for a ULANext mask. Either output pointer may be NULL.
 * Returns 0 on success, -1 if unknown mask. */
int ulanext_tier(uint8_t mask, int *n_ink, int *n_paper);

/* -------------------------------------------------------- classic palette */

/* Build the 16-colour ULA/TS2068 palette. out[8] becomes bright_black. */
void classic_16_palette(rgba_t out[16], rgba_t bright_black);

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
 * Call attr_ctx_free when done; it frees the owned palettes but not the
 * borrowed bank pointers. */
int attr_ctx_init(zxn_attr_ctx_t *ctx);
/* Initialise a classic context with a custom bright black colour.
 * Returns 0 on success, -1 on error. */
int attr_ctx_init_bright(zxn_attr_ctx_t *ctx, rgba_t bright_black);
/* Free the owned palettes and clear ctx to zero. Borrowed banks are not freed. */
void attr_ctx_free(zxn_attr_ctx_t *ctx);

/* Decode an attribute byte to ink and paper colours. Either output pointer
 * may be NULL. Unknown or missing banks fall back to black. */
void decode_attribute_colors(uint8_t attr_byte, const zxn_attr_ctx_t *ctx,
                                 rgba_t *ink, rgba_t *paper);

/* Choose an attribute grid for a 256x192 image.
 * mode_8x1 == 0: 24x32 grid (8x8 cells); != 0: 192x32 grid (8x1 cells).
 * attrs_out must have 24*32 or 192*32 bytes.
 * Returns rows written (24 or 192), or -1 on error. */
int choose_attributes(const rgb_t *img, const zxn_attr_ctx_t *ctx,
                          int mode_8x1, uint8_t *attrs_out);
/* Expand 24x32 or 192x32 attributes to the 192x32 scanline grid.
 * Returns 0 on success, -1 on error. */
int expand_attributes(const uint8_t *attrs, int rows,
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
int find_best_pairs(const rgb_t *helper_9bit, int mode_8x1,
                                      zxn_pair_t *out);
/* Best two colours for a 512x192 SHR image. Writes c_paper and c_ink and
 * returns the hires attr byte (0x38 on error). */
uint8_t choose_shr_colors(const rgb_t *img, const zxn_attr_ctx_t *ctx,
                                  rgba_t *c_paper, rgba_t *c_ink);

/* ------------------------------------------------------- legacy dithering */

/* Ordered or two-colour dither using 192x32 scanline attributes.
 * bitmap_grid_out receives 24*32*8 bytes (one byte per cell row). */
int legacy_dither_ordered_bayer(const rgb_t *img,
                                    const uint8_t *attr_scanlines_192x32,
                                    const zxn_attr_ctx_t *ctx, int use_bayer,
                                    uint8_t *bitmap_grid_out, rgb_t *preview_out);
/* Error-diffusion dither using 192x32 scanline attributes.
 * bitmap_grid_out receives 24*32*8 bytes (one byte per cell row). */
int legacy_dither_diffusion(const rgb_t *img,
                                      const uint8_t *attr_scanlines_192x32,
                                      const zxn_attr_ctx_t *ctx, const char *kernel,
                                      double error_clamp,
                                      uint8_t *bitmap_grid_out, rgb_t *preview_out);

/* ------------------------------------------------------ ZX attribute dither */

/* Dither attribute cells using 192x32 scanline attributes.
 * bitmap_grid_out receives 24*32*8 bytes (one byte per cell row). */
int dither_attribute_cells(const rgb_t *img,
                               const uint8_t *attr_scanlines_192x32,
                               const zxn_attr_ctx_t *ctx,
                               const zxn_dither_options_t *opt,
                               uint8_t *bitmap_grid_out, rgb_t *preview_out);

/* ------------------------------------------------------------- packing */

/* Pack a ZX Spectrum screen: bitmap_grid is 24*32*8 cell bytes, attr_grid is
 * 24*32 attributes. out receives 6912 bytes. Returns 0/-1. */
int pack_zx_screen(const uint8_t *bitmap_grid, const uint8_t *attr_grid,
                       uint8_t *out);
/* Pack an SHC screen: bitmap_grid is 24*32*8 cell bytes, attr_rows is 192*32
 * scanline attributes. out receives 12288 bytes. Returns 0/-1. */
int pack_shc_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows,
                        uint8_t *out);
/* Pack an MLT screen: bitmap_grid is 24*32*8 cell bytes, attr_rows is 192*32
 * scanline attributes. out receives 12288 bytes. Returns 0/-1. */
int pack_mlt_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows,
                        uint8_t *out);
/* Pack an MC screen: bitmap_grid is 24*32*8 cell bytes, attr_rows is 192*32
 * scanline attributes. out receives 12288 bytes. Returns 0/-1. */
int pack_mc_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows,
                       uint8_t *out);
/* Pack a 512x192 SHR linear bitmap. linear_bitmap is 512*192/8 = 12288 bytes;
 * out receives 12288 bytes. Returns 0/-1. */
int pack_shr_screen(const uint8_t *linear_bitmap, uint8_t *out);
/* Convert 320x256 row-major indices to the column-major Layer 2 layout.
 * out receives 320*256 = 81920 bytes. Returns 0/-1. */
int pack_sl2_320(const uint8_t *indices, uint8_t *out);
/* Pack a 640x256 4-bit nibble grid to column-pair Layer 2 bytes.
 * out receives 640*256/2 = 81920 bytes. Returns 0/-1. */
int pack_sl2_640(const uint8_t *nibble_grid, uint8_t *out);
/* Encode n palette colours as 8-bit bytes (n bytes) or 9-bit byte pairs
 * (2*n bytes). bits must be 8 or 9 and n must be 1..ZXN_MAX_PALETTE_COLORS.
 * out_len may be NULL. Returns 0 on success, -1 on error. */
int encode_palette(const rgba_t *pal, int n, int bits,
                             uint8_t *out, size_t *out_len);
/* Build a ULANext palette extension: mask byte, ink bank entries, then paper
 * bank entries (for mask 0xFF only one 8-bit paper byte). bits is 8 or 9.
 * out_len may be NULL. Returns 0 on success, -1 on error. */
int build_ulanext(uint8_t mask, const rgba_t *ink_bank, int ink_n,
                                const rgba_t *paper_bank, int paper_n,
                                int bits, uint8_t *out, size_t *out_len);
/* Encode a 64-colour ULAplus palette to 64 palette bytes. Returns 0/-1. */
int build_ulaplus(const rgba_t pal64[64], uint8_t out[64]);

/* ------------------------------------------- libzxntools compatibility API */

/* Build a standard palette: n = 1 (2 colours), 2 (4 colours), 4 (16 ULA
 * colours) or 8 (256 colours). Unsupported n returns an empty palette. */
pal_t palette(int n);
/* Check a PLUS3DOS header and checksum. Returns the payload size, or 0 if the
 * header is not valid. */
uint32_t plus3dos(uint8_t *buf);
/* Write up to 256 palette entries as 9-bit Next palette bytes. */
void nextpal(pal_t pal, FILE *out);
/* Write raw indexed bytes at width by height and depth bits per pixel.
 * swap != 0 swaps the pixel order within each byte. */
void writezxn(ixed_t ixed, int width, int height, int depth, int swap, FILE *out);
/* Return the library version number. Print it to stderr when print != 0. */
int libzxntoolsver(int print);

#ifdef __cplusplus
}
#endif

#endif /* ZXNIMAGE_H */

/*
 * libretroimage - generic retro image library.
 *
 * Covers RGBA/gray images, palettes, indexed images and bitmaps, colour grid
 * quantization, palette builders, the dither engine, PPM/PAM image and
 * palette helpers, and the generic old libzxntools compatibility functions.
 * ZX Spectrum Next formats and algorithms are built on top of this library.
 */
#ifndef RETROIMAGE_H
#define RETROIMAGE_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RETRO_MAX_PALETTE_SIZE 256
#define RETRO_MAX_PALETTE_COLORS 257

/* Library version. Macros are the compile-time version; the data and
 * functions report the version of the loaded library at run time. */
#define RETROIMAGE_VERSION_MAJOR 3
#define RETROIMAGE_VERSION_MINOR 0
#define RETROIMAGE_VERSION_PATCH 0
#define RETROIMAGE_VERSION 0x030000
#define RETROIMAGE_VERSION_STRING "3.00.00"
#define RETROIMAGE_DATE "20261228"

typedef struct retro_version_t {
    const char *name;
    int major;
    int minor;
    int patch;
    unsigned code;           /* 0xMMmmpp */
    const char *string;      /* "M.mm.pp" */
    const char *date;        /* "YYYYMMDD" */
} retro_version_t;

extern const retro_version_t retro_image_version;
const retro_version_t *retro_version_info(void);
int libretroimagever(int print);

#define R 0
#define G 1
#define B 2
#define A 3
#define PAL3TO8(X) ((((int)(X)) * 510 + 7) / 14)
#define PAL8TO3(X) ((((int)(X)) * 14 + 255) / 510)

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

/* Small unpacked 8-bit RGB triple. */
typedef struct {
    uint8_t r, g, b;
} retro_rgb8_t;

/* Colour distance metric. */
typedef enum {
    RETRO_METRIC_OKLAB = 0,
    RETRO_METRIC_LINEAR,
    RETRO_METRIC_RGB
} retro_metric_t;

/* Simple palette selection method. */
typedef enum {
    RETRO_METHOD_AUTO = 0,
    RETRO_METHOD_LEGACY,
    RETRO_METHOD_KMEANS,
    RETRO_METHOD_CUBE,
    RETRO_METHOD_GRID
} retro_method_t;

/* Options for retro_choose_palette. Zero fields select defaults. */
typedef struct {
    int size;                /* 2..256 (default 16) */
    int bits;                /* colour grid: 8 or 9 (default 9) */
    const char *dither;      /* any algorithm name or alias (default "bayer") */
    retro_method_t method;   /* default RETRO_METHOD_AUTO */
    retro_metric_t metric;   /* default RETRO_METRIC_OKLAB */
    double weight_power;     /* <= 0 means method default */
    unsigned seed;
} retro_palette_options_t;

/* Result of retro_choose_palette. Call retro_palette_result_free when done. */
typedef struct {
    char method[16];         /* method that ran */
    pal_t palette;           /* selected colours */
    char note[160];          /* optional message, e.g. padding note */
} retro_palette_result_t;

/* Options for the dithering engine. Call retro_dither_options_init or
 * retro_dither_options_default before use. */
typedef struct {
    char algorithm[24];      /* canonical algorithm, "bayer" becomes "bayer8" */
    int linear;              /* mix in linear light (default 1) */
    int serpentine;          /* alternate scan direction (default 1) */
    double strength;         /* 0..2, default 1.0 */
    double error_clamp;      /* mixing-space error clamp, default 0.3 */
    double pair_beta;        /* palette ordered pair penalty, default 0.25 */
    int pair_candidates;     /* default 12 */
    uint32_t seed;
} retro_dither_options_t;

/* ------------------------------------------------------------------ colour */

/* Snap a colour to the 9-bit (3:3:3) grid. Alpha becomes 255. */
rgba_t retro_quantize_9bit(rgba_t c);
/* Snap a colour to the 8-bit (3:3:2) grid. Alpha becomes 255. */
rgba_t retro_quantize_8bit(rgba_t c);
/* Pack RGB as an 8-bit RRRGGGBB colour byte. */
uint8_t retro_rgb_to_8bit_byte(rgba_t c);
/* Encode RGB as two 9-bit colour bytes. Either output pointer may be NULL. */
void retro_rgb_to_9bit_bytes(rgba_t c, uint8_t *byte0, uint8_t *byte1);
/* Decode two 9-bit colour bytes to RGB. Alpha is 255. */
rgba_t retro_9bit_bytes_to_rgb(uint8_t byte0, uint8_t byte1);
/* Decode an 8-bit RRRGGGBB byte to RGB. Alpha is 255. */
rgba_t retro_8bit_byte_to_rgb(uint8_t value);
/* Return weighted brightness 299*R + 587*G + 114*B. */
int retro_luma(rgba_t c);

/* ----------------------------------------------------------- dither names */

/* Canonical name for an algorithm name or alias, or NULL if unknown. */
const char *retro_dither_canonical(const char *name);
/* Non-zero if the name is one of the original four legacy dithers. */
int retro_dither_is_legacy(const char *name);
/* 0 = none, 1 = two-color (threshold), 2 = multicolor (error diffusion),
 * -1 = unknown name. */
int retro_dither_classify(const char *name);

/* ------------------------------------------------------------ image utils */

/* Allocate a zeroed image with alpha set to 255. Returns x = y = 0 and
 * dat = NULL on error. */
rgb_t retro_image_alloc(int w, int h);
/* Free an image and clear the rgb_t to zero. */
void retro_image_free(rgb_t *img);
/* Load a P3 or P6 PPM file. Alpha becomes 255. Returns 0 on success, -1 on
 * error; on error *out is not changed. */
int retro_image_load_ppm(const char *path, rgb_t *out);
/* Save an image as a binary P6 PPM file. Returns 0 on success, -1 on error. */
int retro_image_save_ppm(const char *path, const rgb_t *img);
/* Center-crop src to the target aspect ratio and allocate out.
 * Returns 0 on success, -1 on error. */
int retro_image_crop_aspect(const rgb_t *src, int target_w, int target_h,
                            rgb_t *out);
/* Resize src to w by h with bilinear sampling and allocate out.
 * Returns 0 on success, -1 on error. */
int retro_image_resize(const rgb_t *src, int w, int h, rgb_t *out);

/* ------------------------------------------------------- palette builders */

/* Simple-palette builders also available directly (sizes in colours).
 * out receives *out_n colours; out_n is at least 2 and at most the requested
 * size. Each returns 0 on success, -1 on error. */
/* Legacy indexed palette: most frequent distinct image colours. */
int retro_build_indexed_palette(const rgb_t *img, int size, rgba_t *out, int *out_n);
/* Legacy no-dither palette: median cut over image colours. */
int retro_build_nodither_palette(const rgb_t *img, int size, rgba_t *out, int *out_n);
/* Legacy corner median-cut palette. */
int retro_build_corner_mediancut_palette(const rgb_t *img, int size, rgba_t *out, int *out_n);
/* K-means palette on the 8-bit or 9-bit colour grid. weight_power <= 0 uses
 * the method default. Returns 0 on success, -1 on error. */
int retro_build_kmeans_palette(const rgb_t *img, int size, int bits,
                               retro_metric_t metric, double weight_power,
                               unsigned seed, rgba_t *out, int *out_n);
/* Cube palette on the 8-bit or 9-bit colour grid. weight_power <= 0 uses the
 * method default. Returns 0 on success, -1 on error. */
int retro_build_cube_palette(const rgb_t *img, int size, int bits,
                             retro_metric_t metric, double weight_power,
                             unsigned seed, rgba_t *out, int *out_n);

/* Fill opt with the default palette options. Does nothing if opt is NULL. */
void retro_palette_options_default(retro_palette_options_t *opt);
/* Validate options and resolve the simple palette method. Returns a static
 * method name ("grid", "kmeans", "cube", "legacy") or NULL if invalid. */
const char *retro_palette_resolve_method(const retro_palette_options_t *opt);
/* Choose a simple palette for img. opt may be NULL for defaults. Returns 0 on
 * success, -1 on error. Call retro_palette_result_free on success. */
int retro_choose_palette(const rgb_t *img, const retro_palette_options_t *opt,
                         retro_palette_result_t *out);
/* Free the palette in r and clear the result to zero. */
void retro_palette_result_free(retro_palette_result_t *r);

/* ------------------------------------------------------ dithering engine */

/* Fill opt with defaults and the canonical form of algorithm.
 * Returns 0 on success, -1 on NULL opt or unknown algorithm. */
int retro_dither_options_init(retro_dither_options_t *opt, const char *algorithm);
/* Fill opt with default options ("floyd-steinberg"). Does nothing if NULL. */
void retro_dither_options_default(retro_dither_options_t *opt);

/* Threshold maps */
/* Fill out with an n by n Bayer matrix of ranks 0..n*n-1 in row-major order.
 * n must be a power of two. Returns 0 on success, -1 on error. */
int retro_bayer_matrix(int n, int *out);
/* Fill out with the 4x4 halftone ranks 0..15. */
void retro_halftone4_ranks(int out[16]);
/* Fill out with an n by n blue-noise rank matrix 0..n*n-1. sigma > 0 controls
 * the kernel width; seed controls the random start. Returns 0 on success,
 * -1 on error. */
int retro_blue_noise_ranks(int n, double sigma, uint32_t seed, int *out);
/* Fill out (w*h) with thresholds in (0,1) from a dither algorithm name.
 * Returns 0 on success, -1 on error. */
int retro_threshold_map(const char *algorithm, int w, int h, uint32_t seed,
                        double strength, double *out);

/* Palette context: indices_out receives w*h indices into the palette as given
 * (first occurrence for duplicate colours). preview_out may be NULL.
 * Returns 0 on success, -1 on error. */
int retro_dither_palette(const rgb_t *img, const rgba_t *pal, int n,
                         const retro_dither_options_t *opt,
                         uint8_t *indices_out, rgb_t *preview_out);
/* Pair context: ink and paper are per-pixel arrays (w*h); mask_out receives
 * w*h bytes set to 1 where the ink colour is selected. preview_out may be
 * NULL. Returns 0 on success, -1 on error. */
int retro_dither_pairs(const rgb_t *img, const rgba_t *ink,
                       const rgba_t *paper, const retro_dither_options_t *opt,
                       uint8_t *mask_out, rgb_t *preview_out);
/* Attribute-cell context: ink and paper hold one colour per cell in row-major
 * order for cells of cell_w by cell_h pixels. The image size must be a
 * multiple of the cell size. mask_out receives w*h bytes set to 1 where ink
 * is selected. preview_out may be NULL. Returns 0 on success, -1 on error. */
int retro_dither_cells(const rgb_t *img, const rgba_t *cell_ink,
                       const rgba_t *cell_paper, int cell_w, int cell_h,
                       const retro_dither_options_t *opt,
                       uint8_t *mask_out, rgb_t *preview_out);

/* Drop-in adapters. Each returns 0 on success, -1 on error; preview_out may
 * be NULL. */
/* Dither to 8-bit indices: indices_out receives w*h indices. */
int retro_dither_indexed_8bit(const rgb_t *img, const rgba_t *pal, int n,
                              const retro_dither_options_t *opt,
                              uint8_t *indices_out, rgb_t *preview_out);
/* Dither to nibbles: packed_out receives (w/2)*h high-nibble-first bytes and
 * nibble_grid_out receives w*h indices. */
int retro_dither_nibble_packed(const rgb_t *img, const rgba_t *pal, int n,
                               const retro_dither_options_t *opt,
                               uint8_t *packed_out, uint8_t *nibble_grid_out,
                               rgb_t *preview_out);
/* Dither to a two-colour SHR linear bitmap: linear_bitmap_out receives one
 * bit per pixel, row-major ((w/8)*h bytes). */
int retro_dither_shr_two_color(const rgb_t *img, rgba_t c_paper,
                               rgba_t c_ink, const retro_dither_options_t *opt,
                               uint8_t *linear_bitmap_out, rgb_t *preview_out);

/* Legacy dithering. All take mode "none", "bayer", "floyd-steinberg" or
 * "atkinson" (aliases accepted) and error_clamp in 0..255 units. preview_out
 * may be NULL. Each returns 0 on success, -1 on error. */
/* Dither to palette indices: indices_out receives w*h indices. */
int retro_legacy_dither_indexed(const rgb_t *img, const rgba_t *pal, int n,
                                const char *mode, double error_clamp,
                                uint8_t *indices_out, rgb_t *preview_out);
/* Dither to nibbles: packed_out receives high-nibble-first bytes ((w/2)*h)
 * and nibbles_out receives w*h indices. */
int retro_legacy_dither_nibble(const rgb_t *img, const rgba_t *pal, int n,
                               const char *mode, double error_clamp,
                               uint8_t *packed_out, uint8_t *nibbles_out,
                               rgb_t *preview_out);
/* Dither a two-colour image to a linear bitmap: bitmap_out receives one bit
 * per pixel, row-major ((w/8)*h bytes; width must be a multiple of 8). */
int retro_legacy_dither_shr(const rgb_t *img, rgba_t c_paper, rgba_t c_ink,
                            const char *mode, double error_clamp,
                            uint8_t *bitmap_out, rgb_t *preview_out);
/* Legacy attribute-cell dither: cell_ink and cell_paper hold one colour per
 * cell for cells of cell_w by cell_h pixels. mode is "none", "bayer",
 * "floyd-steinberg" or "atkinson" (aliases accepted). mask_out receives w*h
 * bytes set to 1 where ink is selected. preview_out may be NULL. Returns 0 on
 * success, -1 on error. */
int retro_legacy_dither_cells(const rgb_t *img, const rgba_t *cell_ink,
                              const rgba_t *cell_paper, int cell_w, int cell_h,
                              const char *mode, double error_clamp,
                              uint8_t *mask_out, rgb_t *preview_out);

/* ------------------------------------------------------------- packing */

/* Pack a row-major nibble grid (w*h values 0..15, w even) into high-nibble-
 * first bytes. out receives (w/2)*h bytes. Returns 0/-1. */
int retro_pack_nibbles(const uint8_t *nibble_grid, int w, int h, uint8_t *out);

/* ------------------------------------------- libzxntools compatibility API */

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
/* Free a bitmap. */
void free_bm(bm_t i);
/* Free an indexed image and its palette. */
void free_ixed(ixed_t i);
/* Free a palette allocation. */
void free_pal(pal_t p);
/* Free an RGB or grayscale image allocation. */
void free_rgb(rgb_t r);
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
/* Write an image as a P5 PGM (gray != 0) or P6 PPM (gray == 0). */
void writergb(rgb_t v, FILE *out);
/* Return the index of the nearest palette colour to color. */
int palix(rgba_t color, pal_t pal);
/* Return the index of the nearest palette colour to a gray byte. */
int palixg(uint8_t gray, pal_t pal);

#ifdef __cplusplus
}
#endif

#endif /* RETROIMAGE_H */

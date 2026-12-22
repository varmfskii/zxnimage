//
// Created by alex on 12/21/26.
//

#ifndef ZXNIMAGE3_H
#define ZXNIMAGE3_H
#define PAMPREFIX
#include <stdint.h>
#include <stdio.h>
#ifdef PAMPREFIX
#include <netpbm/pam.h>
#else
#include <pam.h>
#endif

#define ZXNV 0x030000
#define ZXND "20261222"

#define PAL_TYPE_NONE     0u /* generic / unsplit indexed palette (incl. pal_next_slots / readpal) */
#define PAL_TYPE_ULA      1u /* classic 16-color ULA */
#define PAL_TYPE_ULAPLUS  2u /* 64-entry ULA+ */
#define PAL_TYPE_ULANEXT  3u /* split ink/paper ULANext */

#define DIT_NONE     0
#define DIT_BAYER    1
#define DIT_FS       2
#define DIT_JJN      3
#define DIT_STUCKI   4
#define DIT_ATKINSON 5
#define DIT_ORDERED  6
#define DIT_RANDOM   7

#define ZXN_DIT_CLAMP_NONE 0

#define ORDER_LINEAR   0
#define ORDER_SPECTRUM 1
#define ORDER_SHR      2

typedef struct {
    uint8_t r, g, b, a;
} rgba_t;

typedef struct {
    int w, h;
    rgba_t *px;
} rgb_t;

typedef struct {
    rgba_t *dat;
    uint8_t ink;
    uint8_t paper;
    uint16_t l     : 11; /* 0..2047 */
    uint16_t type  : 4;  /* PAL_TYPE_* (0..15) */
    uint16_t x9bit : 1;  /* 0 = 8-bit, 1 = 9-bit */
} pal_t;

typedef struct {
    int w, h;
    uint8_t *attr; /* per-cell attribute byte */
} agrid_t;

typedef struct {
    int w, h;
    uint8_t *idx;  /* per-pixel palette index */
} ixed_t;

typedef struct {
    uint32_t ink_colors : 9;
    uint32_t pap_colors : 9;
    uint32_t ulanext    : 1;
    uint32_t ulaplus    : 1;
    uint32_t x9bit      : 1;
    uint32_t            : 11;
    const rgba_t *bright_black;
} ulactx_t;

typedef struct {
    int mode;        /* DIT_* */
    int bayer_size;  /* 0 for auto / power-of-two */
    int err_clamp;   /* 0 for unclamped */
    int perceptual;  /* non-zero for perceptual distance */
    unsigned seed;   /* for DIT_RANDOM */
} zxn_dither_cfg_t;

void set_verbose(int level);

rgb_t fit_rgb(rgb_t src, int w, int h, int flags);
void free_rgb(rgb_t img);

void free_pal(pal_t pal);
void free_agrid(agrid_t grid);
void free_ixed(ixed_t img);

pal_t make_ula_pal(rgb_t img, ulactx_t ula);
pal_t make_ulaplus_pal(rgb_t img, ulactx_t ula);
pal_t make_ulanext_pal(rgb_t img, ulactx_t ula);
pal_t make_indexed_palette(rgb_t img, size_t count, ulactx_t ula);
uint8_t *solve_attrs(rgb_t img, pal_t pal, ulactx_t ula);
uint8_t *dither_ixed(rgb_t img, const uint8_t *attrs, pal_t pal, ulactx_t ula);
uint8_t *pack_scr_bitmap(const uint8_t *bits, int w, int h, size_t *out_len);
uint8_t *pack_pal_bytes(pal_t pal, size_t *out_len);
/* Linear packers */
uint8_t *pack_pal(pal_t pal, size_t *out_len);
uint8_t *pack_ula(const uint8_t *bits, int w, int h, size_t *out_len);
uint8_t *pack_attr(const uint8_t *attrs, int cols, int rows, ulactx_t ula, size_t *out_len);
/* Reordering helpers for non-linear layouts */
uint8_t *reorder_rows(const uint8_t *src, size_t row_bytes, int h, int order);
uint8_t *reorder_cells(const uint8_t *src, int cols, int rows, int order);
int write_all(FILE *fp, const uint8_t *buf, size_t len);
int write_ordered_plane(FILE *fp, const uint8_t *src, size_t row_bytes,
                        int rows, int order);
int write_ordered_cells(FILE *fp, const uint8_t *src, int cols, int rows,
                        int order);
int load_ppm(const char *path, rgb_t *out_img);
void free_ppm(rgb_t *img);
#endif // ZXNIMAGE3_H

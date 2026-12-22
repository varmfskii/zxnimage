//
// Created by alex on 12/21/26.
//

#ifndef ZXNIMAGE_ZXN_PRIV_H
#define ZXNIMAGE_ZXN_PRIV_H
/* zxn_priv.h (only what pal_ulaplus.c / pal_ulanext.c / pal_slots.c need) */
#include "zxnimage3.h"

typedef struct csc_t {
    rgba_t c;
    double wt;
} csc_t;

typedef struct cpairs_t {
    rgba_t ink, paper;
    double wt;
} cpairs_t;

rgba_t ula_px(rgb_t img, int x, int y);
rgba_t q8(rgba_t c);
rgba_t q9(rgba_t c);
rgba_t qbits(rgba_t c, int bits);
uint8_t to_n8(rgba_t c);
void to_n9(rgba_t c, uint8_t *hi, uint8_t *lo);
uint8_t to_ulp(rgba_t c);
int has_rgb(const rgba_t *buf, int len, rgba_t c);
pal_t pal_from_buf(const rgba_t *buf, int n);
void ula_tiers(uint8_t mask, int *ni, int *npe);
void ula_sc_add(csc_t **arr, int *n, int *cap, rgba_t c, double w);
void ula_fill_q(rgba_t *dst, int *out_n, int max_n, const csc_t *src, int n, int bits);
int ula_cmp_sc(const void *a, const void *b);
int ula_cmp_luma_pair(const void *a, const void *b);
#endif // ZXNIMAGE_ZXN_PRIV_H

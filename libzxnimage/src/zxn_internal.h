#ifndef ZXN_INTERNAL_H
#define ZXN_INTERNAL_H

#include "../zxnimage.h"
#include "../../libretroimage/src/retro_internal.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Version data for the loaded library. */
#define ZXN_VERSION_DATA { \
    "libzxnimage", \
    ZXNIMAGE_VERSION_MAJOR, \
    ZXNIMAGE_VERSION_MINOR, \
    ZXNIMAGE_VERSION_PATCH, \
    ZXNIMAGE_VERSION, \
    ZXNIMAGE_VERSION_STRING, \
    ZXNIMAGE_DATE \
}

/* ZX Spectrum Next internal types and data */
typedef struct {
    uint8_t attr;
    rgba_t ink, paper;
} attr_cand_t;

typedef struct {
    int gsize, ncell, gp;
    int present[RETRO_MAX_GRID];
    double *hp; /* ncell x gp, row-major */
} bank_hist_t;

/* Attribute cell mode helpers */
int zxn_mode_8x1(const char *mode);
int zxn_mode_valid(const char *mode);
int interleaved_offset(int y, int bx);

/* cell histograms for bank solvers. hist layout: ncell * gp */
int zxn_cell_histograms(const int *gidx, int w, int h, int mode_8x1, int grid_size,
                        double *hist /* ncell*grid_size, zeroed by caller*/,
                        int *ncell_out);

int zxn_choose_banks_impl(const rgb_t *img, const zxn_palette_options_t *opt,
                          const char *method, zxn_palette_result_t *out);

/* module function prototypes */
int same_rgb(rgba_t a, rgba_t b);
void bank_hist_free(bank_hist_t *h);
int bank_hist_build(const rgb_t *img, int mode_8x1, int bits, bank_hist_t *out);
double mix_cost(double pa, double pb, double ab, double beta, int dither);
void fit_size(int *bank, int len, int size, int fill);
int find_int(const int *arr, int n, int v);
int kmeans_idx(const double *d, int gp, const double *w, int k,
               zxn_rng_t *rng, const unsigned char *allowed, int iters,
               const int *init_centers, int init_n, int *centers_out);
void assign_pairs_cost(const double *hp, int ncell, int gp, const double *d,
                       const int *ink, int ni, const int *pap, int np,
                       double beta, int dither,
                       int *ai, int *ap, double *total,
                       double *s_out, double *best_pair_g);
double best_color_for_aggregate(const double *hagg, int nused, int gp,
                                const double *d, const int *pc, const int *cand,
                                int ncand, double beta, int dither);
void reseed_empty(int *bank, int nbank, const int *a_bank, int ncell,
                  const double *served, int gp, const unsigned char *allowed);
int update_bank(const double *hp, int ncell, int gp, const double *d,
                const int *this_bank, int n_this, const int *other_bank, int n_other,
                const int *a_this, const int *a_other,
                const int *cand, int ncand, double beta, int dither,
                int *new_bank);
int select_ulanext_banks_full(const rgb_t *img, int mode_8x1, uint8_t mask,
                              int bits, zxn_metric_t metric, int dither, double beta,
                              int iters, unsigned seed, rgba_t *ink_rgb,
                              rgba_t *pap_rgb, double *cost_out);
void compute_cell_pairs(const double *hp, int ncell, int gp, const double *d,
                        double beta, int dither, int max_cand,
                        int *a_out, int *b_out, double *wa_out, double *wb_out);
int select_ulanext_banks_pairs(const rgb_t *img, int mode_8x1, uint8_t mask,
                               int bits, zxn_metric_t metric, int dither, double beta,
                               unsigned seed, double weight_power, double min_share,
                               rgba_t *ink_rgb, rgba_t *pap_rgb, double *cost_out);
int select_ff_banks(const rgb_t *img, int mode_8x1, int bits,
                    zxn_metric_t metric, int dither, double beta,
                    int shortlist, int exhaustive, unsigned seed,
                    rgba_t *ink_rgb, rgba_t *pap_rgb, double *cost_out);
void legacy_extend_unique(rgba_t *target, int *tn, int limit,
                          const rgba_t *cand, int ncand);
int legacy_banks(const rgb_t *helper, const zxn_pair_t *pairs, int npairs,
                 uint8_t mask, rgba_t *ink_bank, int *ink_n_out,
                 rgba_t *paper_bank, int *paper_n_out);
int assign_attributes_impl(const rgb_t *img, int mode_8x1, uint8_t mask,
                           const rgba_t *ink_bank, int n_ink,
                           const rgba_t *paper_bank, int n_pap,
                           int bits, zxn_metric_t metric, double beta, int dither,
                           uint8_t *attrs_out);
int build_helper_9bit(const rgb_t *img, rgb_t *out);
const char *method_name(zxn_method_t m);
int method_valid_simple(zxn_method_t m);
int method_valid_banks(zxn_method_t m);

#endif /* ZXN_INTERNAL_H */

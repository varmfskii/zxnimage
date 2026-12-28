#ifndef ZXN_INTERNAL_H
#define ZXN_INTERNAL_H

#include "../zxnimage.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define ZXN_MAX_GRID 512

typedef struct {
    uint64_t state;
} zxn_rng_t;

void zxn_rng_seed(zxn_rng_t *rng, uint64_t seed);
uint64_t zxn_rng_u64(zxn_rng_t *rng);
double zxn_rng_double(zxn_rng_t *rng);         /* [0, 1) */
int zxn_rng_weighted(zxn_rng_t *rng, const double *w, int n);
int zxn_rng_below(zxn_rng_t *rng, int n);

/* colour helpers shared by modules */
uint8_t zxn_q3(uint8_t v);
uint8_t zxn_q2(uint8_t v);
uint8_t zxn_expand3(uint8_t q3);

/* colour grid and metric */
int zxn_grid_size(int bits);
void zxn_make_grid(int bits, zxn_rgb_t *grid);
int zxn_grid_index(zxn_rgb_t c, int bits);
void zxn_grid_histogram(const zxn_image_t *img, int bits, double *w);
void zxn_to_space(zxn_rgb_t c, zxn_metric_t metric, double out[3]);
double zxn_sq_dist_space(const double a[3], const double b[3]);
int zxn_distance_matrix(const zxn_rgb_t *colors, int n, zxn_metric_t metric, double *d);
double zxn_linear_channel(uint8_t v);
int zxn_metric_valid(zxn_metric_t m);
int zxn_mode_8x1(const char *mode);
int zxn_mode_valid(const char *mode);

/* cell histograms for bank solvers. hist layout: ncell * gp, gidx are grid
 * indices; present maps compressed index -> grid index. */
void zxn_grid_index_image(const zxn_image_t *img, int bits, int *gidx);
int zxn_cell_histograms(const int *gidx, int w, int h, int mode_8x1, int grid_size,
                        double *hist /*ncell*grid_size, zeroed by caller*/,
                        int *ncell_out);

#define ZXN_BAYER8_INIT { \
    {0, 32, 8, 40, 2, 34, 10, 42}, \
    {48, 16, 56, 24, 50, 18, 58, 26}, \
    {12, 44, 4, 36, 14, 46, 6, 38}, \
    {60, 28, 52, 20, 62, 30, 54, 22}, \
    {3, 35, 11, 43, 1, 33, 9, 41}, \
    {51, 19, 59, 27, 49, 17, 57, 25}, \
    {15, 47, 7, 39, 13, 45, 5, 37}, \
    {63, 31, 55, 23, 61, 29, 53, 21} }

double zxn_point_segment_sq_dist(zxn_rgb_t p, zxn_rgb_t a, zxn_rgb_t b);
int zxn_nearest_palette_rgb(zxn_rgb_t p, const zxn_rgb_t *pal, int n);

int zxn_choose_banks_impl(const zxn_image_t *img, const zxn_palette_options_t *opt,
                          const char *method, zxn_palette_result_t *out);


/* ---- shared internal types and data ---- */
typedef struct {
    uint8_t attr;
    zxn_rgb_t ink, paper;
} attr_cand_t;

typedef struct {
    int gsize, ncell, gp;
    int present[ZXN_MAX_GRID];
    double *hp; /* ncell x gp, row-major */
} bank_hist_t;

typedef struct {
    zxn_rgb_t rgb;
    uint32_t w;
    int ord;
} mitem_t;

typedef struct {
    int start, end;
} mbox_t;

typedef struct {
    int dx, dy;
    double w;
} ntap_t;

typedef struct {
    int dx, dy;
    double w;
} tap_t;

typedef struct {
    const char *name;
    double div;
    int ntaps;
    ntap_t taps[12];
} nkernel_t;

typedef struct { int x, y; } pt_t;

typedef int (*pick_fn)(void *ctx, size_t idx, const double v[3], double chosen[3]);

typedef struct {
    const double *pal_space;
    int n;
} pick_palette_ctx_t;

typedef struct {
    const double *ink_space;
    const double *paper_space;
} pick_pair_ctx_t;

extern const char *const ORDERED[];
extern const char *const LEGACY[];
extern const nkernel_t NKERNELS[];
extern const int BAYER8[8][8];


/* module function prototypes */
int same_rgb(zxn_rgb_t a, zxn_rgb_t b);
void bank_hist_free(bank_hist_t *h);
int bank_hist_build(const zxn_image_t *img, int mode_8x1, int bits, bank_hist_t *out);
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
int select_ulanext_banks_full(const zxn_image_t *img, int mode_8x1, uint8_t mask,
                                     int bits, zxn_metric_t metric, int dither, double beta,
                                     int iters, unsigned seed, zxn_rgb_t *ink_rgb,
                                     zxn_rgb_t *pap_rgb, double *cost_out);
void compute_cell_pairs(const double *hp, int ncell, int gp, const double *d,
                               double beta, int dither, int max_cand,
                               int *a_out, int *b_out, double *wa_out, double *wb_out);
int select_ulanext_banks_pairs(const zxn_image_t *img, int mode_8x1, uint8_t mask,
                                      int bits, zxn_metric_t metric, int dither, double beta,
                                      unsigned seed, double weight_power, double min_share,
                                      zxn_rgb_t *ink_rgb, zxn_rgb_t *pap_rgb, double *cost_out);
int select_ff_banks(const zxn_image_t *img, int mode_8x1, int bits,
                           zxn_metric_t metric, int dither, double beta,
                           int shortlist, int exhaustive, unsigned seed,
                           zxn_rgb_t *ink_rgb, zxn_rgb_t *pap_rgb, double *cost_out);
void legacy_extend_unique(zxn_rgb_t *target, int *tn, int limit,
                                 const zxn_rgb_t *cand, int ncand);
int legacy_banks(const zxn_image_t *helper, const zxn_pair_t *pairs, int npairs,
                        uint8_t mask, zxn_rgb_t *ink_bank, int *ink_n_out,
                        zxn_rgb_t *paper_bank, int *paper_n_out);
int assign_attributes_impl(const zxn_image_t *img, int mode_8x1, uint8_t mask,
                                  const zxn_rgb_t *ink_bank, int n_ink,
                                  const zxn_rgb_t *paper_bank, int n_pap,
                                  int bits, zxn_metric_t metric, double beta, int dither,
                                  uint8_t *attrs_out);
int build_helper_9bit(const zxn_image_t *img, zxn_image_t *out);
int next_pow2_clamped(int value, int min_val, int max_val);
int in_list(const char *const *list, const char *key);
const char *alias_name(const char *key);
int validate_options(const zxn_dither_options_t *opt);
void add_shifted(double *energy, int n, const double *kernel, int center, double sign);
void rgb_to_mix(zxn_rgb_t c, int linear, double out[3]);
int algo_family(const char *algo);
double sqd3(const double a[3], const double b[3]);
int nearest_in_space(const double v[3], const double *pal_space, int u);
const nkernel_t *find_kernel(const char *name);
int hilbert_order(int w, int h, pt_t **out);
double clampd(double v, double lo, double hi);
int pick_palette(void *ctx, size_t idx, const double v[3], double chosen[3]);
int pick_pair(void *ctx, size_t idx, const double v[3], double chosen[3]);
int run_riemersma(int w, int h, size_t total, const double *src_space,
                         const zxn_dither_options_t *opt,
                         pick_fn pick, void *pick_ctx, unsigned char *tokens);
int run_diffusion(int w, int h, const double *src_space,
                         const zxn_dither_options_t *opt, const nkernel_t *ker,
                         pick_fn pick, void *pick_ctx, unsigned char *tokens);
int dither_palette_impl(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                               const zxn_dither_options_t *opt,
                               uint8_t *indices_out, zxn_image_t *preview_out);
int dither_pairs_impl(const zxn_image_t *img, const zxn_rgb_t *ink_rgb,
                             const zxn_rgb_t *paper_rgb, const zxn_dither_options_t *opt,
                             uint8_t *mask_out, zxn_image_t *preview_out);
int clamp_int(int v, int lo, int hi);
long sq_rgb_dist(zxn_rgb_t a, zxn_rgb_t b);
int nearest_pal(zxn_rgb_t p, const zxn_rgb_t *pal, int n);
int get_legacy_kernel(const char *canon, const tap_t **taps, int *ntaps);
int legacy_indexed_or_nibble(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                                    const char *mode, double error_clamp, int nibble,
                                    uint8_t *indices_out, zxn_image_t *preview_out);
int ppm_token(FILE *fp, char *buf, size_t cap);
int parse_int_token(const char *tok, int *out);
int read_int_token(FILE *fp, int *out);
uint8_t scale_channel(int value, int maxval);
int interleaved_offset(int y, int bx);
zxn_rgb_t idx9_rgb(uint16_t idx);
int build_items_9bit(const zxn_image_t *img, mitem_t *items);
void sort_items_channel(mitem_t *items, int start, int end, int ch, mitem_t *tmp);
int median_cut_buckets(mitem_t *items, int n_items, int target, mbox_t *boxes);
zxn_rgb_t bucket_centroid_9bit(const mitem_t *items, int s, int e);
int rgb_in_list(const zxn_rgb_t *list, int n, zxn_rgb_t c);
int build_ranked_items(const mitem_t *items, int n, int *order);
int region_argmin(const double *row, int n);
void stable_argsort_int(const int *vals, int n, int *order);
const char *method_name(zxn_method_t m);
int method_valid_simple(zxn_method_t m);
int method_valid_banks(zxn_method_t m);
void pad_palette(zxn_rgb_t *pal, int *pn, int size, char *note);

/* libzxntools compatibility helpers */
int pam_base_format(int format);
int pam_plain_bit(FILE *fp, uint32_t *out);
int pam_plain_sample(FILE *fp, uint32_t *out);
int pam_read_bits_row(FILE *fp, uint32_t *row, int width);
int pam_read_samples_row(FILE *fp, uint32_t *row, int xsize, int depth, int bps);
int pam_read_row(const struct pam *inpam, uint32_t *row, int xsize, int depth);

#endif /* ZXN_INTERNAL_H */

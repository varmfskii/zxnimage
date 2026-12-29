#ifndef RETRO_INTERNAL_H
#define RETRO_INTERNAL_H

#include "../retroimage.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define RETRO_MAX_GRID 512
#define ZXN_MAX_GRID RETRO_MAX_GRID

/* Version data for the loaded library. */
#define RETRO_VERSION_DATA { \
    "libretroimage", \
    RETROIMAGE_VERSION_MAJOR, \
    RETROIMAGE_VERSION_MINOR, \
    RETROIMAGE_VERSION_PATCH, \
    RETROIMAGE_VERSION, \
    RETROIMAGE_VERSION_STRING, \
    RETROIMAGE_DATE \
}

typedef struct {
    uint64_t state;
} zxn_rng_t;

void zxn_rng_seed(zxn_rng_t *rng, uint64_t seed);
uint64_t zxn_rng_u64(zxn_rng_t *rng);
double zxn_rng_double(zxn_rng_t *rng);
int zxn_rng_weighted(zxn_rng_t *rng, const double *w, int n);
int zxn_rng_below(zxn_rng_t *rng, int n);

uint8_t zxn_q2(uint8_t v);

/* colour grid and metric */
int zxn_grid_size(int bits);
void zxn_make_grid(int bits, rgba_t *grid);
int zxn_grid_index(rgba_t c, int bits);
void zxn_grid_histogram(const rgb_t *img, int bits, double *w);
void zxn_to_space(rgba_t c, retro_metric_t metric, double out[3]);
double zxn_sq_dist_space(const double a[3], const double b[3]);
int zxn_distance_matrix(const rgba_t *colors, int n, retro_metric_t metric, double *d);
double zxn_linear_channel(uint8_t v);
int zxn_metric_valid(retro_metric_t m);
void zxn_grid_index_image(const rgb_t *img, int bits, int *gidx);

#define ZXN_BAYER8_INIT { \
    {0, 32, 8, 40, 2, 34, 10, 42}, \
    {48, 16, 56, 24, 50, 18, 58, 26}, \
    {12, 44, 4, 36, 14, 46, 6, 38}, \
    {60, 28, 52, 20, 62, 30, 54, 22}, \
    {3, 35, 11, 43, 1, 33, 9, 41}, \
    {51, 19, 59, 27, 49, 17, 57, 25}, \
    {15, 47, 7, 39, 13, 45, 5, 37}, \
    {63, 31, 55, 23, 61, 29, 53, 21} }

double zxn_point_segment_sq_dist(rgba_t p, rgba_t a, rgba_t b);

/* shared internal types and data */
typedef struct {
    rgba_t rgb;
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

int in_list(const char *const *list, const char *key);
const char *alias_name(const char *key);
int find_int(const int *arr, int n, int v);
int kmeans_idx(const double *d, int gp, const double *w, int k,
               zxn_rng_t *rng, const unsigned char *allowed, int iters,
               const int *init_centers, int init_n, int *centers_out);
int next_pow2_clamped(int value, int min_val, int max_val);
int validate_options(const retro_dither_options_t *opt);
void add_shifted(double *energy, int n, const double *kernel, int center, double sign);
void rgb_to_mix(rgba_t c, int linear, double out[3]);
int algo_family(const char *algo);
double sqd3(const double a[3], const double b[3]);
int nearest_in_space(const double v[3], const double *pal_space, int u);
const nkernel_t *find_kernel(const char *name);
int hilbert_order(int w, int h, pt_t **out);
double clampd(double v, double lo, double hi);
int pick_palette(void *ctx, size_t idx, const double v[3], double chosen[3]);
int pick_pair(void *ctx, size_t idx, const double v[3], double chosen[3]);
int run_riemersma(int w, int h, size_t total, const double *src_space,
                  const retro_dither_options_t *opt,
                  pick_fn pick, void *pick_ctx, unsigned char *tokens);
int run_diffusion(int w, int h, const double *src_space,
                  const retro_dither_options_t *opt, const nkernel_t *ker,
                  pick_fn pick, void *pick_ctx, unsigned char *tokens);
int dither_palette_impl(const rgb_t *img, const rgba_t *pal, int n,
                        const retro_dither_options_t *opt,
                        uint8_t *indices_out, rgb_t *preview_out);
int dither_pairs_impl(const rgb_t *img, const rgba_t *ink_rgb,
                      const rgba_t *paper_rgb, const retro_dither_options_t *opt,
                      uint8_t *mask_out, rgb_t *preview_out);
int clamp_int(int v, int lo, int hi);
int get_legacy_kernel(const char *canon, const tap_t **taps, int *ntaps);
int legacy_indexed_or_nibble(const rgb_t *img, const rgba_t *pal, int n,
                             const char *mode, double error_clamp, int nibble,
                             uint8_t *indices_out, rgb_t *preview_out);
int ppm_token(FILE *fp, char *buf, size_t cap);
int parse_int_token(const char *tok, int *out);
int read_int_token(FILE *fp, int *out);
uint8_t scale_channel(int value, int maxval);
rgba_t idx9_rgb(uint16_t idx);
int build_items_9bit(const rgb_t *img, mitem_t *items);
void sort_items_channel(mitem_t *items, int start, int end, int ch, mitem_t *tmp);
int median_cut_buckets(mitem_t *items, int n_items, int target, mbox_t *boxes);
rgba_t bucket_centroid_9bit(const mitem_t *items, int s, int e);
int rgb_in_list(const rgba_t *list, int n, rgba_t c);
void pad_palette(rgba_t *pal, int *pn, int size, char *note);
int build_ranked_items(const mitem_t *items, int n, int *order);
int region_argmin(const double *row, int n);
void stable_argsort_int(const int *vals, int n, int *order);

/* libzxntools compatibility helpers */
int pam_base_format(int format);
int pam_plain_bit(FILE *fp, uint32_t *out);
int pam_plain_sample(FILE *fp, uint32_t *out);
int pam_read_bits_row(FILE *fp, uint32_t *row, int width);
int pam_read_samples_row(FILE *fp, uint32_t *row, int xsize, int depth, int bps);
int pam_read_row(const struct pam *inpam, uint32_t *row, int xsize, int depth);

#endif /* RETRO_INTERNAL_H */

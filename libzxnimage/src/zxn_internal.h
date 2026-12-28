#ifndef ZXN_INTERNAL_H
#define ZXN_INTERNAL_H

#include "../zxnimage.h"
#include <stddef.h>
#include <stdint.h>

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

#endif /* ZXN_INTERNAL_H */

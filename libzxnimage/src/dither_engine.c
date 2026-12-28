#include "zxn_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --------------------------------------------------------------- options */

void zxn_dither_options_default(zxn_dither_options_t *opt)
{
    if (!opt) return;
    memset(opt, 0, sizeof(*opt));
    snprintf(opt->algorithm, sizeof(opt->algorithm), "floyd-steinberg");
    opt->linear = 1;
    opt->serpentine = 1;
    opt->strength = 1.0;
    opt->error_clamp = 0.3;
    opt->pair_beta = 0.25;
    opt->pair_candidates = 12;
    opt->seed = 0;
}

int zxn_dither_options_init(zxn_dither_options_t *opt, const char *algorithm)
{
    const char *canon;
    if (!opt) return -1;
    zxn_dither_options_default(opt);
    canon = zxn_dither_canonical(algorithm);
    if (!canon) return -1;
    if (strcmp(canon, "bayer") == 0)
        canon = "bayer8";
    snprintf(opt->algorithm, sizeof(opt->algorithm), "%s", canon);
    return 0;
}

static int validate_options(const zxn_dither_options_t *opt)
{
    const char *c;
    if (!opt) return 0;
    if (!isfinite(opt->strength) || opt->strength < 0.0 || opt->strength > 2.0) return 0;
    if (!isfinite(opt->error_clamp) || opt->error_clamp <= 0.0) return 0;
    if (!isfinite(opt->pair_beta) || opt->pair_beta < 0.0 || opt->pair_candidates < 2) return 0;
    c = zxn_dither_canonical(opt->algorithm);
    if (!c) return 0;
    if (strcmp(c, "bayer") == 0) c = "bayer8";
    return strcmp(c, opt->algorithm) == 0;
}

/* -------------------------------------------------------- threshold maps */

int zxn_bayer_matrix(int n, int *out)
{
    int *cur, *next;
    int size = 1;
    if (!out || n < 1 || (n & (n - 1)) != 0 || (long long)n * n > INT_MAX)
        return -1;
    cur = malloc(sizeof(int));
    if (!cur) return -1;
    cur[0] = 0;
    while (size < n) {
        next = malloc(sizeof(int) * (size_t)(size * 2) * (size_t)(size * 2));
        if (!next) { free(cur); return -1; }
        for (int r = 0; r < size; r++) {
            for (int c = 0; c < size; c++) {
                int v = cur[r * size + c];
                next[r * (2 * size) + c] = 4 * v;
                next[r * (2 * size) + c + size] = 4 * v + 2;
                next[(r + size) * (2 * size) + c] = 4 * v + 3;
                next[(r + size) * (2 * size) + c + size] = 4 * v + 1;
            }
        }
        free(cur);
        cur = next;
        size *= 2;
    }
    memcpy(out, cur, sizeof(int) * (size_t)(n * n));
    free(cur);
    return 0;
}

void zxn_halftone4_ranks(int out[16])
{
    static const int ht[16] = {12, 5, 6, 13, 4, 0, 1, 7, 11, 3, 2, 8, 15, 10, 9, 14};
    memcpy(out, ht, sizeof(ht));
}

static void add_shifted(double *energy, int n, const double *kernel, int center, double sign)
{
    int pr = center / n;
    int pc = center % n;
    for (int r = 0; r < n; r++) {
        int kr = r - pr;
        if (kr < 0) kr += n;
        for (int c = 0; c < n; c++) {
            int kc = c - pc;
            if (kc < 0) kc += n;
            energy[r * n + c] += sign * kernel[kr * n + kc];
        }
    }
}

int zxn_blue_noise_ranks(int n, double sigma, uint32_t seed, int *out)
{
    if (!out || n < 1 || (long long)n * n > INT_MAX || !isfinite(sigma) || sigma <= 0.0)
        return -1;
    int total = n * n;
    double *g = malloc((size_t)n * sizeof(*g));
    double *kernel = malloc((size_t)total * sizeof(*kernel));
    double *energy = calloc((size_t)total, sizeof(*energy));
    unsigned char *pattern = calloc((size_t)total, 1);
    unsigned char *base, *work;
    int *ranks = calloc((size_t)total, sizeof(int));
    double *e;
    if (!g || !kernel || !energy || !pattern || !ranks) {
        free(g); free(kernel); free(energy); free(pattern); free(ranks);
        return -1;
    }
    for (int i = 0; i < n; i++) {
        int dist = i < n - i ? i : n - i;
        g[i] = exp(-((double)dist * (double)dist) / (2.0 * sigma * sigma));
    }
    for (int r = 0; r < n; r++)
        for (int c = 0; c < n; c++)
            kernel[r * n + c] = g[r] * g[c];

    int k = total / 10;
    if (k < 1) k = 1;
    zxn_rng_t rng;
    zxn_rng_seed(&rng, seed);
    int placed = 0;
    while (placed < k) {
        int p = zxn_rng_below(&rng, total);
        if (!pattern[p]) {
            pattern[p] = 1;
            placed++;
        }
    }
    for (int p = 0; p < total; p++)
        if (pattern[p])
            add_shifted(energy, n, kernel, p, 1.0);

    for (int it = 0; it < total; it++) {
        int tight = 0;
        double best = -DBL_MAX;
        for (int p = 0; p < total; p++)
            if (pattern[p] && energy[p] > best) { best = energy[p]; tight = p; }
        pattern[tight] = 0;
        add_shifted(energy, n, kernel, tight, -1.0);
        int voidp = 0;
        best = DBL_MAX;
        for (int p = 0; p < total; p++)
            if (!pattern[p] && energy[p] < best) { best = energy[p]; voidp = p; }
        pattern[voidp] = 1;
        add_shifted(energy, n, kernel, voidp, 1.0);
        if (voidp == tight)
            break;
    }
    base = malloc((size_t)total);
    work = malloc((size_t)total);
    e = malloc((size_t)total * sizeof(*e));
    if (!base || !work || !e) {
        free(g); free(kernel); free(energy); free(pattern); free(ranks);
        free(base); free(work); free(e);
        return -1;
    }
    memcpy(base, pattern, (size_t)total);
    memcpy(work, pattern, (size_t)total);
    memcpy(e, energy, (size_t)total * sizeof(*e));
    for (int r = k - 1; r >= 0; r--) {
        int tight = 0;
        double best = -DBL_MAX;
        for (int p = 0; p < total; p++)
            if (work[p] && e[p] > best) { best = e[p]; tight = p; }
        work[tight] = 0;
        add_shifted(e, n, kernel, tight, -1.0);
        ranks[tight] = r;
    }
    memcpy(work, base, (size_t)total);
    memcpy(e, energy, (size_t)total * sizeof(*e));
    for (int r = k; r < total; r++) {
        int voidp = 0;
        double best = DBL_MAX;
        for (int p = 0; p < total; p++)
            if (!work[p] && e[p] < best) { best = e[p]; voidp = p; }
        work[voidp] = 1;
        add_shifted(e, n, kernel, voidp, 1.0);
        ranks[voidp] = r;
    }
    memcpy(out, ranks, sizeof(int) * (size_t)total);
    free(g); free(kernel); free(energy); free(pattern); free(ranks);
    free(base); free(work); free(e);
    return 0;
}

int zxn_threshold_map(const char *algorithm, int w, int h, uint32_t seed,
                      double strength, double *out)
{
    const char *canon;
    size_t npix;
    if (!out || w <= 0 || h <= 0 || !isfinite(strength))
        return -1;
    npix = (size_t)w * (size_t)h;
    if ((size_t)w != npix / (size_t)h || npix > SIZE_MAX / sizeof(*out))
        return -1;
    canon = zxn_dither_canonical(algorithm);
    if (!canon) return -1;
    if (strcmp(canon, "bayer") == 0) canon = "bayer8";
    if (strcmp(canon, "noise") == 0) {
        zxn_rng_t rng;
        zxn_rng_seed(&rng, seed);
        for (size_t i = 0; i < npix; i++)
            out[i] = zxn_rng_double(&rng);
        return 0;
    }
    int *ranks = NULL;
    int side = 0;
    if (strcmp(canon, "halftone4") == 0) {
        side = 4;
        ranks = malloc(16 * sizeof(int));
        if (!ranks) return -1;
        zxn_halftone4_ranks(ranks);
    } else if (strcmp(canon, "bluenoise") == 0) {
        side = 64;
        ranks = malloc(64 * 64 * sizeof(int));
        if (!ranks) return -1;
        if (zxn_blue_noise_ranks(64, 1.5, seed, ranks) != 0) { free(ranks); return -1; }
    } else if (strncmp(canon, "bayer", 5) == 0) {
        side = atoi(canon + 5);
        if (side < 1 || (side & (side - 1)) != 0) { return -1; }
        ranks = malloc((size_t)side * (size_t)side * sizeof(int));
        if (!ranks) return -1;
        if (zxn_bayer_matrix(side, ranks) != 0) { free(ranks); return -1; }
    } else {
        return -1;
    }
    double ntiles = (double)(side * side);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int rank = ranks[(y % side) * side + (x % side)];
            double tile = ((double)rank + 0.5) / ntiles;
            out[(size_t)y * (size_t)w + (size_t)x] = 0.5 + strength * (tile - 0.5);
        }
    }
    free(ranks);
    return 0;
}

/* --------------------------------------------------------- mixing space */

static void rgb_to_mix(zxn_rgb_t c, int linear, double out[3])
{
    if (linear) {
        out[0] = zxn_linear_channel(c.r);
        out[1] = zxn_linear_channel(c.g);
        out[2] = zxn_linear_channel(c.b);
    } else {
        out[0] = (double)c.r / 255.0;
        out[1] = (double)c.g / 255.0;
        out[2] = (double)c.b / 255.0;
    }
}

static int algo_family(const char *algo)
{
    return zxn_dither_classify(algo);
}

static double sqd3(const double a[3], const double b[3])
{
    double dr = a[0] - b[0];
    double dg = a[1] - b[1];
    double db = a[2] - b[2];
    return dr * dr + dg * dg + db * db;
}

static int nearest_in_space(const double v[3], const double *pal_space, int u)
{
    int best = 0;
    double bd = sqd3(v, pal_space);
    for (int i = 1; i < u; i++) {
        const double *p = pal_space + (size_t)i * 3;
        double dr = v[0] - p[0];
        double dg = v[1] - p[1];
        double db = v[2] - p[2];
        double d = dr * dr + dg * dg + db * db;
        if (d < bd) { bd = d; best = i; if (d == 0.0) break; }
    }
    return best;
}

/* ------------------------------------------------------------- kernels */

typedef struct {
    int dx, dy;
    double w;
} ntap_t;

typedef struct {
    const char *name;
    double div;
    int ntaps;
    ntap_t taps[12];
} nkernel_t;

static const nkernel_t NKERNELS[] = {
    {"floyd-steinberg", 16, 4, {{1,0,7},{-1,1,3},{0,1,5},{1,1,1}}},
    {"jarvis", 48, 12, {{1,0,7},{2,0,5},{-2,1,3},{-1,1,5},{0,1,7},{1,1,5},{2,1,3},
                         {-2,2,1},{-1,2,3},{0,2,5},{1,2,3},{2,2,1}}},
    {"stucki", 42, 12, {{1,0,8},{2,0,4},{-2,1,2},{-1,1,4},{0,1,8},{1,1,4},{2,1,2},
                         {-2,2,1},{-1,2,2},{0,2,4},{1,2,2},{2,2,1}}},
    {"burkes", 32, 7, {{1,0,8},{2,0,4},{-2,1,2},{-1,1,4},{0,1,8},{1,1,4},{2,1,2}}},
    {"sierra", 32, 10, {{1,0,5},{2,0,3},{-2,1,2},{-1,1,4},{0,1,5},{1,1,4},{2,1,2},
                         {-1,2,2},{0,2,3},{1,2,2}}},
    {"sierra2", 16, 7, {{1,0,4},{2,0,3},{-2,1,1},{-1,1,2},{0,1,3},{1,1,2},{2,1,1}}},
    {"sierra-lite", 4, 3, {{1,0,2},{-1,1,1},{0,1,1}}},
    {"atkinson", 8, 6, {{1,0,1},{2,0,1},{-1,1,1},{0,1,1},{1,1,1},{0,2,1}}}
};

static const nkernel_t *find_kernel(const char *name)
{
    for (size_t i = 0; i < sizeof(NKERNELS) / sizeof(NKERNELS[0]); i++)
        if (strcmp(NKERNELS[i].name, name) == 0)
            return &NKERNELS[i];
    return NULL;
}

/* Hilber curve order for riemersma. */
typedef struct { int x, y; } pt_t;

static int hilbert_order(int w, int h, pt_t **out)
{
    int side = 1;
    int maxwh = w > h ? w : h;
    if (w <= 0 || h <= 0 || (size_t)w > SIZE_MAX / (size_t)h / sizeof(pt_t))
        return -1;
    while (side < maxwh) {
        if (side > INT_MAX / 2)
            return -1;
        side *= 2;
    }
    pt_t *path = malloc((size_t)w * (size_t)h * sizeof(*path));
    if (!path) return -1;
    int n = 0;
    long long total = (long long)side * side;
    for (long long d = 0; d < total; d++) {
        int x = 0, y = 0;
        long long t = d;
        for (int s = 1; s < side; s *= 2) {
            int rx = (int)(1 & (t / 2));
            int ry = (int)(1 & (t ^ rx));
            if (ry == 0) {
                if (rx == 1) { x = s - 1 - x; y = s - 1 - y; }
                int tmp = x; x = y; y = tmp;
            }
            x += s * rx;
            y += s * ry;
            t /= 4;
        }
        if (x < w && y < h) {
            path[n].x = x;
            path[n].y = y;
            n++;
        }
    }
    *out = path;
    return 0;
}

/* ------------------------------------------------------- palette dither */

static double clampd(double v, double lo, double hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

typedef int (*pick_fn)(void *ctx, size_t idx, const double v[3], double chosen[3]);

typedef struct {
    const double *pal_space;
    int n;
} pick_palette_ctx_t;

static int pick_palette(void *ctx, size_t idx, const double v[3], double chosen[3])
{
    const pick_palette_ctx_t *pc = ctx;
    int bi = nearest_in_space(v, pc->pal_space, pc->n);
    const double *p = pc->pal_space + (size_t)bi * 3;
    (void)idx;
    chosen[0] = p[0];
    chosen[1] = p[1];
    chosen[2] = p[2];
    return bi;
}

typedef struct {
    const double *ink_space;
    const double *paper_space;
} pick_pair_ctx_t;

static int pick_pair(void *ctx, size_t idx, const double v[3], double chosen[3])
{
    const pick_pair_ctx_t *pc = ctx;
    const double *ci = pc->ink_space + idx * 3;
    const double *cp = pc->paper_space + idx * 3;
    int use_ink = sqd3(v, ci) < sqd3(v, cp);
    const double *chosenp = use_ink ? ci : cp;
    chosen[0] = chosenp[0];
    chosen[1] = chosenp[1];
    chosen[2] = chosenp[2];
    return use_ink;
}

/* Shared Riemersma and error-diffusion walks. The callback picks a colour
 * token for one pixel and writes the chosen colour into `chosen`. */
static int run_riemersma(int w, int h, size_t total, const double *src_space,
                         const zxn_dither_options_t *opt,
                         pick_fn pick, void *pick_ctx, unsigned char *tokens)
{
    const int q = 16;
    double weights[16], hist[16][3];
    double logn = log(1.0 / 16.0);
    double wsum = 0.0;
    pt_t *path = NULL;
    for (int i = 0; i < q; i++) {
        weights[i] = exp(logn * (double)i / (double)(q - 1));
        wsum += weights[i];
    }
    for (int i = 0; i < q; i++) {
        weights[i] = weights[i] / wsum * opt->strength;
        hist[i][0] = hist[i][1] = hist[i][2] = 0.0;
    }
    if (hilbert_order(w, h, &path) != 0)
        return -1;
    for (size_t pi = 0; pi < total; pi++) {
        int x = path[pi].x, y = path[pi].y;
        size_t idx = (size_t)y * (size_t)w + (size_t)x;
        const double *s = src_space + idx * 3;
        double v[3], chosen[3];
        for (int c = 0; c < 3; c++) {
            double add = 0.0;
            for (int i = 0; i < q; i++)
                add += weights[i] * hist[i][c];
            v[c] = clampd(s[c] + add, s[c] - opt->error_clamp, s[c] + opt->error_clamp);
        }
        tokens[idx] = (unsigned char)pick(pick_ctx, idx, v, chosen);
        for (int c = q - 1; c >= 1; c--) {
            hist[c][0] = hist[c - 1][0];
            hist[c][1] = hist[c - 1][1];
            hist[c][2] = hist[c - 1][2];
        }
        hist[0][0] = v[0] - chosen[0];
        hist[0][1] = v[1] - chosen[1];
        hist[0][2] = v[2] - chosen[2];
    }
    free(path);
    return 0;
}

static int run_diffusion(int w, int h, const double *src_space,
                         const zxn_dither_options_t *opt, const nkernel_t *ker,
                         pick_fn pick, void *pick_ctx, unsigned char *tokens)
{
    int pw = w + 4;
    double *buf = calloc((size_t)(h + 2) * (size_t)pw * 3, sizeof(*buf));
    if (!buf)
        return -1;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            size_t si = (size_t)y * (size_t)w + (size_t)x;
            for (int c = 0; c < 3; c++)
                buf[((size_t)y * (size_t)pw + (size_t)(x + 2)) * 3 + c] = src_space[si * 3 + c];
        }
    for (int y = 0; y < h; y++) {
        int right = (y % 2 == 0) || !opt->serpentine;
        int start = right ? 0 : w - 1;
        int end = right ? w : -1;
        int dir = right ? 1 : -1;
        for (int x = start; x != end; x += dir) {
            size_t si = (size_t)y * (size_t)w + (size_t)x;
            const double *s = src_space + si * 3;
            double v[3], chosen[3];
            for (int c = 0; c < 3; c++) {
                double acc = buf[((size_t)y * (size_t)pw + (size_t)(x + 2)) * 3 + c];
                v[c] = clampd(acc, s[c] - opt->error_clamp, s[c] + opt->error_clamp);
            }
            tokens[si] = (unsigned char)pick(pick_ctx, si, v, chosen);
            double err[3] = {v[0] - chosen[0], v[1] - chosen[1], v[2] - chosen[2]};
            for (int t = 0; t < ker->ntaps; t++) {
                int nx = x + ker->taps[t].dx * dir;
                int ny = y + ker->taps[t].dy;
                if (nx < 0 || nx >= w || ny >= h) continue;
                double wgt = ker->taps[t].w / ker->div * opt->strength;
                size_t ti = ((size_t)ny * (size_t)pw + (size_t)(nx + 2)) * 3;
                buf[ti + 0] += err[0] * wgt;
                buf[ti + 1] += err[1] * wgt;
                buf[ti + 2] += err[2] * wgt;
            }
        }
    }
    free(buf);
    return 0;
}

static int dither_palette_impl(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                               const zxn_dither_options_t *opt,
                               uint8_t *indices_out, zxn_image_t *preview_out)
{
    int w, h;
    int u = 0;
    zxn_rgb_t uniq_rgb[256];
    double uniq_space[256 * 3];
    int first_idx[256];
    double *src_space = NULL;
    double *thr = NULL;
    unsigned char *tokens = NULL;
    zxn_rgb_t *preview = NULL;
    if (!img || !img->px || !pal || n <= 0 || n > 256 || !indices_out || !validate_options(opt))
        return -1;
    w = img->w;
    h = img->h;
    if (w <= 0 || h <= 0 || (size_t)w > SIZE_MAX / (size_t)h)
        return -1;
    /* dedupe palette keeping first original index */
    for (int i = 0; i < n; i++) {
        int dup = -1;
        for (int k = 0; k < u; k++)
            if (uniq_rgb[k].r == pal[i].r && uniq_rgb[k].g == pal[i].g && uniq_rgb[k].b == pal[i].b) {
                dup = k; break;
            }
        if (dup < 0) {
            uniq_rgb[u] = pal[i];
            first_idx[u] = i;
            u++;
        }
    }
    if (preview_out) {
        *preview_out = zxn_image_alloc(w, h);
        if (!preview_out->px) return -1;
        preview = preview_out->px;
    }
    size_t total = (size_t)w * (size_t)h;
    src_space = malloc(total * 3 * sizeof(*src_space));
    if (!src_space) goto fail;
    for (size_t i = 0; i < total; i++)
        rgb_to_mix(img->px[i], opt->linear, src_space + i * 3);
    for (int i = 0; i < u; i++)
        rgb_to_mix(uniq_rgb[i], opt->linear, uniq_space + (size_t)i * 3);

    int family = algo_family(opt->algorithm);
    if (family == 0) {
        for (size_t i = 0; i < total; i++) {
            int bi = nearest_in_space(src_space + i * 3, uniq_space, u);
            int orig = first_idx[bi];
            indices_out[i] = (uint8_t)orig;
            if (preview) preview[i] = pal[orig];
        }
    } else if (family == 1) {
        thr = malloc(total * sizeof(*thr));
        if (!thr) goto fail;
        if (zxn_threshold_map(opt->algorithm, w, h, opt->seed, opt->strength, thr) != 0)
            goto fail;
        int k = opt->pair_candidates < u ? opt->pair_candidates : u;
        int nn[256];
        double nd[256];
        for (size_t i = 0; i < total; i++) {
            const double *v = src_space + i * 3;
            int cnt = 0;
            for (int ci = 0; ci < u; ci++) {
                const double *p = uniq_space + (size_t)ci * 3;
                double dr = v[0] - p[0], dg = v[1] - p[1], db = v[2] - p[2];
                double d = dr * dr + dg * dg + db * db;
                int pos;
                if (cnt < k) {
                    pos = cnt++;
                } else if (d < nd[k - 1]) {
                    pos = k - 1;
                } else {
                    continue;
                }
                while (pos > 0 && (d < nd[pos - 1] || (d == nd[pos - 1] && ci < nn[pos - 1]))) {
                    nd[pos] = nd[pos - 1];
                    nn[pos] = nn[pos - 1];
                    pos--;
                }
                nd[pos] = d;
                nn[pos] = ci;
            }
            int best_a = nn[0], best_b = nn[0];
            double best_t = 0.0;
            double best_cost = nd[0];
            for (int ai = 0; ai < k; ai++) {
                const double *pa = uniq_space + (size_t)nn[ai] * 3;
                for (int bi = ai + 1; bi < k; bi++) {
                    const double *pb = uniq_space + (size_t)nn[bi] * 3;
                    double ab[3] = {pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2]};
                    double ab2 = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2];
                    double va[3] = {v[0] - pa[0], v[1] - pa[1], v[2] - pa[2]};
                    double dot = va[0] * ab[0] + va[1] * ab[1] + va[2] * ab[2];
                    double t = ab2 > 0.0 ? clampd(dot / ab2, 0.0, 1.0) : 0.0;
                    double rx = va[0] - t * ab[0];
                    double ry = va[1] - t * ab[1];
                    double rz = va[2] - t * ab[2];
                    double resid = rx * rx + ry * ry + rz * rz;
                    double cost = resid + opt->pair_beta * t * (1.0 - t) * ab2;
                    if (cost < best_cost) {
                        best_cost = cost;
                        best_a = nn[ai];
                        best_b = nn[bi];
                        best_t = t;
                    }
                }
            }
            int pick_b = best_t > thr[i];
            int orig = first_idx[pick_b ? best_b : best_a];
            indices_out[i] = (uint8_t)orig;
            if (preview) preview[i] = pal[orig];
        }
    } else {
        pick_palette_ctx_t pctx = {uniq_space, u};
        tokens = malloc(total);
        if (!tokens) goto fail;
        if (strcmp(opt->algorithm, "riemersma") == 0) {
            if (run_riemersma(w, h, total, src_space, opt, pick_palette, &pctx, tokens) != 0)
                goto fail;
        } else {
            const nkernel_t *ker = find_kernel(opt->algorithm);
            if (!ker) goto fail;
            if (run_diffusion(w, h, src_space, opt, ker, pick_palette, &pctx, tokens) != 0)
                goto fail;
        }
        for (size_t i = 0; i < total; i++) {
            int orig = first_idx[tokens[i]];
            indices_out[i] = (uint8_t)orig;
            if (preview) preview[i] = pal[orig];
        }
    }
    free(src_space);
    free(thr);
    free(tokens);
    return 0;

fail:
    free(src_space);
    free(thr);
    free(tokens);
    if (preview_out)
        zxn_image_free(preview_out);
    return -1;
}

int zxn_dither_palette(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                       const zxn_dither_options_t *opt,
                       uint8_t *indices_out, zxn_image_t *preview_out)
{
    return dither_palette_impl(img, pal, n, opt, indices_out, preview_out);
}

/* ---------------------------------------------------------- pair dither */

static int dither_pairs_impl(const zxn_image_t *img, const zxn_rgb_t *ink_rgb,
                             const zxn_rgb_t *paper_rgb, const zxn_dither_options_t *opt,
                             uint8_t *mask_out, zxn_image_t *preview_out)
{
    int w, h;
    size_t total;
    double *src_space = NULL, *ci_space = NULL, *cp_space = NULL;
    unsigned char *tok = NULL;
    zxn_rgb_t *preview = NULL;
    if (!img || !img->px || !ink_rgb || !paper_rgb || !mask_out || !validate_options(opt))
        return -1;
    w = img->w;
    h = img->h;
    if (w <= 0 || h <= 0 || (size_t)w > SIZE_MAX / (size_t)h)
        return -1;
    total = (size_t)w * (size_t)h;
    src_space = malloc(total * 3 * sizeof(double));
    ci_space = malloc(total * 3 * sizeof(double));
    cp_space = malloc(total * 3 * sizeof(double));
    if (!src_space || !ci_space || !cp_space) goto fail;
    for (size_t i = 0; i < total; i++) {
        rgb_to_mix(img->px[i], opt->linear, src_space + i * 3);
        rgb_to_mix(ink_rgb[i], opt->linear, ci_space + i * 3);
        rgb_to_mix(paper_rgb[i], opt->linear, cp_space + i * 3);
    }
    if (preview_out) {
        *preview_out = zxn_image_alloc(w, h);
        if (!preview_out->px) goto fail;
        preview = preview_out->px;
    }
    int family = algo_family(opt->algorithm);
    if (family == 0 || family == 1) {
        double *thr = NULL;
        if (family == 1) {
            thr = malloc(total * sizeof(*thr));
            if (!thr) goto fail;
            if (zxn_threshold_map(opt->algorithm, w, h, opt->seed, opt->strength, thr) != 0) {
                free(thr); goto fail;
            }
        }
        for (size_t i = 0; i < total; i++) {
            const double *s = src_space + i * 3;
            const double *ci = ci_space + i * 3;
            const double *cp = cp_space + i * 3;
            double ax = ci[0] - cp[0], ay = ci[1] - cp[1], az = ci[2] - cp[2];
            double denom = ax * ax + ay * ay + az * az;
            double t = 0.0;
            if (denom > 0.0)
                t = ((s[0] - cp[0]) * ax + (s[1] - cp[1]) * ay + (s[2] - cp[2]) * az) / denom;
            double th = family == 0 ? 0.5 : thr[i];
            int m = clampd(t, 0.0, 1.0) > th;
            if (denom <= 0.0) m = 0;
            mask_out[i] = (uint8_t)m;
            if (preview) preview[i] = m ? ink_rgb[i] : paper_rgb[i];
        }
        free(thr);
    } else {
        pick_pair_ctx_t pctx = {ci_space, cp_space};
        tok = malloc(total);
        if (!tok) goto fail;
        if (strcmp(opt->algorithm, "riemersma") == 0) {
            if (run_riemersma(w, h, total, src_space, opt, pick_pair, &pctx, tok) != 0)
                goto fail;
        } else {
            const nkernel_t *ker = find_kernel(opt->algorithm);
            if (!ker) goto fail;
            if (run_diffusion(w, h, src_space, opt, ker, pick_pair, &pctx, tok) != 0)
                goto fail;
        }
        for (size_t i = 0; i < total; i++) {
            const double *ci = ci_space + i * 3;
            const double *cp = cp_space + i * 3;
            double ax = ci[0] - cp[0], ay = ci[1] - cp[1], az = ci[2] - cp[2];
            double denom = ax * ax + ay * ay + az * az;
            int m = tok[i] && denom > 0.0;
            mask_out[i] = (uint8_t)m;
            if (preview) preview[i] = m ? ink_rgb[i] : paper_rgb[i];
        }
    }
    free(src_space);
    free(ci_space);
    free(cp_space);
    free(tok);
    return 0;

fail:
    free(src_space);
    free(ci_space);
    free(cp_space);
    free(tok);
    if (preview_out)
        zxn_image_free(preview_out);
    return -1;
}

int zxn_dither_pairs(const zxn_image_t *img, const zxn_rgb_t *ink,
                     const zxn_rgb_t *paper, const zxn_dither_options_t *opt,
                     uint8_t *mask_out, zxn_image_t *preview_out)
{
    return dither_pairs_impl(img, ink, paper, opt, mask_out, preview_out);
}

/* ------------------------------------------------------------ adapters */

int zxn_dither_indexed_8bit(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                            const zxn_dither_options_t *opt,
                            uint8_t *indices_out, zxn_image_t *preview_out)
{
    return dither_palette_impl(img, pal, n, opt, indices_out, preview_out);
}

int zxn_dither_nibble_packed(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                             const zxn_dither_options_t *opt,
                             uint8_t *packed_out, uint8_t *nibble_grid_out,
                             zxn_image_t *preview_out)
{
    if (!img || !img->px || img->w <= 0 || img->h <= 0 || img->w % 2 != 0 || !packed_out)
        return -1;
    int npal = n < 16 ? n : 16;
    size_t total = (size_t)img->w * (size_t)img->h;
    uint8_t *idx = malloc(total);
    if (!idx) return -1;
    if (dither_palette_impl(img, pal, npal, opt, idx, preview_out) != 0) {
        free(idx);
        return -1;
    }
    int w = img->w, h = img->h, rb = w / 2;
    for (int y = 0; y < h; y++) {
        for (int bx = 0; bx < rb; bx++) {
            uint8_t hi = (uint8_t)(idx[(size_t)y * (size_t)w + (size_t)bx * 2] & 0x0F);
            uint8_t lo = (uint8_t)(idx[(size_t)y * (size_t)w + (size_t)bx * 2 + 1] & 0x0F);
            packed_out[(size_t)y * (size_t)rb + (size_t)bx] = (uint8_t)((hi << 4) | lo);
        }
    }
    if (nibble_grid_out)
        memcpy(nibble_grid_out, idx, total);
    free(idx);
    return 0;
}

int zxn_dither_shr_two_color(const zxn_image_t *img, zxn_rgb_t c_paper,
                             zxn_rgb_t c_ink, const zxn_dither_options_t *opt,
                             uint8_t *linear_bitmap_out, zxn_image_t *preview_out)
{
    int w = 512, h = 192;
    if (!img || !img->px || !linear_bitmap_out || img->w != w || img->h != h)
        return -1;
    size_t total = (size_t)w * (size_t)h;
    zxn_rgb_t *ink = malloc(total * sizeof(*ink));
    zxn_rgb_t *paper = malloc(total * sizeof(*paper));
    uint8_t *mask = malloc(total);
    if (!ink || !paper || !mask) {
        free(ink); free(paper); free(mask);
        return -1;
    }
    for (size_t i = 0; i < total; i++) { ink[i] = c_ink; paper[i] = c_paper; }
    int rc = dither_pairs_impl(img, ink, paper, opt, mask, preview_out);
    if (rc == 0) {
        for (int y = 0; y < h; y++) {
            for (int bx = 0; bx < 64; bx++) {
                uint8_t byte_val = 0;
                for (int dx = 0; dx < 8; dx++)
                    if (mask[(size_t)y * 512 + (size_t)(bx * 8 + dx)])
                        byte_val |= (uint8_t)(1u << (7 - dx));
                linear_bitmap_out[(size_t)y * 64 + (size_t)bx] = byte_val;
            }
        }
    }
    free(ink); free(paper); free(mask);
    return rc;
}

int zxn_dither_attribute_cells(const zxn_image_t *img,
                               const uint8_t *attr_scanlines_192x32,
                               const zxn_attr_ctx_t *ctx,
                               const zxn_dither_options_t *opt,
                               uint8_t *bitmap_grid_out, zxn_image_t *preview_out)
{
    int w = 256, h = 192;
    if (!img || !img->px || !attr_scanlines_192x32 || !ctx || !bitmap_grid_out ||
        img->w != w || img->h != h)
        return -1;
    size_t total = (size_t)w * (size_t)h;
    zxn_rgb_t *ink = malloc(total * sizeof(*ink));
    zxn_rgb_t *paper = malloc(total * sizeof(*paper));
    uint8_t *mask = malloc(total);
    uint8_t *packed = malloc((size_t)h * 32);
    if (!ink || !paper || !mask || !packed) {
        free(ink); free(paper); free(mask); free(packed);
        return -1;
    }
    for (int y = 0; y < h; y++) {
        for (int bx = 0; bx < 32; bx++) {
            zxn_rgb_t ci, cp;
            zxn_decode_attribute_colors(attr_scanlines_192x32[(size_t)y * 32 + (size_t)bx],
                                        ctx, &ci, &cp);
            for (int dx = 0; dx < 8; dx++) {
                size_t idx = (size_t)y * 256 + (size_t)(bx * 8 + dx);
                ink[idx] = ci;
                paper[idx] = cp;
            }
        }
    }
    int rc = dither_pairs_impl(img, ink, paper, opt, mask, preview_out);
    if (rc == 0) {
        for (int y = 0; y < h; y++)
            for (int bx = 0; bx < 32; bx++) {
                uint8_t byte_val = 0;
                for (int dx = 0; dx < 8; dx++)
                    if (mask[(size_t)y * 256 + (size_t)(bx * 8 + dx)])
                        byte_val |= (uint8_t)(1u << (7 - dx));
                packed[(size_t)y * 32 + (size_t)bx] = byte_val;
            }
        for (int by = 0; by < 24; by++)
            for (int bx = 0; bx < 32; bx++)
                for (int dy = 0; dy < 8; dy++)
                    bitmap_grid_out[((size_t)by * 32 + (size_t)bx) * 8 + (size_t)dy] =
                        packed[(size_t)(by * 8 + dy) * 32 + (size_t)bx];
    }
    free(ink); free(paper); free(mask); free(packed);
    return rc;
}

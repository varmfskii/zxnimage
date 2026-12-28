#include "zxn_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const int BAYER8[8][8] = ZXN_BAYER8_INIT;

static int clamp_int(int v, int lo, int hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static long sq_rgb_dist(zxn_rgb_t a, zxn_rgb_t b)
{
    long dr = (long)a.r - b.r;
    long dg = (long)a.g - b.g;
    long db = (long)a.b - b.b;
    return dr * dr + dg * dg + db * db;
}

static int nearest_pal(zxn_rgb_t p, const zxn_rgb_t *pal, int n)
{
    int best = 0;
    long best_d = -1;
    for (int i = 0; i < n; i++) {
        long d = sq_rgb_dist(p, pal[i]);
        if (best_d < 0 || d < best_d) {
            best_d = d;
            best = i;
            if (d == 0) break;
        }
    }
    return best;
}

typedef struct {
    int dx, dy;
    double w;
} tap_t;

static int get_legacy_kernel(const char *canon, const tap_t **taps, int *ntaps)
{
    static const tap_t fs[] = {
        {1, 0, 7.0 / 16.0}, {-1, 1, 3.0 / 16.0},
        {0, 1, 5.0 / 16.0}, {1, 1, 1.0 / 16.0}
    };
    static const tap_t atk[] = {
        {1, 0, 1.0 / 8.0}, {2, 0, 1.0 / 8.0},
        {-1, 1, 1.0 / 8.0}, {0, 1, 1.0 / 8.0},
        {1, 1, 1.0 / 8.0}, {0, 2, 1.0 / 8.0}
    };
    if (strcmp(canon, "floyd-steinberg") == 0) {
        *taps = fs; *ntaps = 4; return 0;
    }
    if (strcmp(canon, "atkinson") == 0) {
        *taps = atk; *ntaps = 6; return 0;
    }
    return -1;
}

static int legacy_indexed_or_nibble(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                                    const char *mode, double error_clamp, int nibble,
                                    uint8_t *indices_out, zxn_image_t *preview_out)
{
    const char *canon;
    int w, h, npal;
    zxn_rgb_t out_pal[16];
    if (!img || !img->px || !pal || n <= 0 || n > 256 || !indices_out ||
        img->w <= 0 || img->h <= 0 || !isfinite(error_clamp) || error_clamp < 0.0)
        return -1;
    canon = zxn_dither_canonical(mode);
    if (!canon)
        return -1;
    if (strcmp(canon, "none") != 0 && strcmp(canon, "bayer") != 0 &&
        strcmp(canon, "floyd-steinberg") != 0 && strcmp(canon, "atkinson") != 0)
        return -1;
    w = img->w;
    h = img->h;
    npal = nibble ? (n < 16 ? n : 16) : n;
    if (npal <= 0) return -1;
    if (nibble) {
        if (w % 2 != 0) return -1;
        for (int i = 0; i < npal; i++) out_pal[i] = pal[i];
    }
    zxn_rgb_t *preview = NULL;
    if (preview_out) {
        *preview_out = zxn_image_alloc(w, h);
        if (!preview_out->px) return -1;
        preview = preview_out->px;
    }
    if (strcmp(canon, "none") == 0 || strcmp(canon, "bayer") == 0) {
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                zxn_rgb_t p = img->px[(size_t)y * (size_t)w + (size_t)x];
                zxn_rgb_t sample = p;
                if (strcmp(canon, "bayer") == 0) {
                    double bias = ((double)(BAYER8[y & 7][x & 7] + 0.5) / 64.0 - 0.5) * 48.0;
                    sample.r = (uint8_t)clamp_int((int)rint((double)p.r + bias), 0, 255);
                    sample.g = (uint8_t)clamp_int((int)rint((double)p.g + bias), 0, 255);
                    sample.b = (uint8_t)clamp_int((int)rint((double)p.b + bias), 0, 255);
                }
                int idx = nearest_pal(sample, nibble ? out_pal : pal, npal);
                if (nibble) idx &= 0x0F;
                indices_out[(size_t)y * (size_t)w + (size_t)x] = (uint8_t)idx;
                if (preview)
                    preview[(size_t)y * (size_t)w + (size_t)x] = nibble ? out_pal[idx] : pal[idx];
            }
        }
        return 0;
    }
    const tap_t *taps;
    int ntaps;
    if (get_legacy_kernel(canon, &taps, &ntaps) != 0) {
        if (preview_out) zxn_image_free(preview_out);
        return -1;
    }
    size_t total = (size_t)w * (size_t)h;
    double *buf = malloc(total * 3 * sizeof(*buf));
    if (!buf) {
        if (preview_out) zxn_image_free(preview_out);
        return -1;
    }
    for (size_t i = 0; i < total; i++) {
        buf[i * 3 + 0] = (double)img->px[i].r;
        buf[i * 3 + 1] = (double)img->px[i].g;
        buf[i * 3 + 2] = (double)img->px[i].b;
    }
    const zxn_rgb_t *use_pal = nibble ? out_pal : pal;
    for (int y = 0; y < h; y++) {
        int dir = (y % 2 == 0) ? 1 : -1;
        int start = dir > 0 ? 0 : w - 1;
        int end = dir > 0 ? w : -1;
        for (int x = start; x != end; x += dir) {
            size_t idx = (size_t)y * (size_t)w + (size_t)x;
            zxn_rgb_t orig = img->px[idx];
            double tr = fmax((double)orig.r - error_clamp,
                             fmin((double)orig.r + error_clamp, buf[idx * 3 + 0]));
            double tg = fmax((double)orig.g - error_clamp,
                             fmin((double)orig.g + error_clamp, buf[idx * 3 + 1]));
            double tb = fmax((double)orig.b - error_clamp,
                             fmin((double)orig.b + error_clamp, buf[idx * 3 + 2]));
            zxn_rgb_t sample;
            sample.r = (uint8_t)clamp_int((int)rint(tr), 0, 255);
            sample.g = (uint8_t)clamp_int((int)rint(tg), 0, 255);
            sample.b = (uint8_t)clamp_int((int)rint(tb), 0, 255);
            int pidx = nearest_pal(sample, use_pal, npal);
            if (nibble) pidx &= 0x0F;
            zxn_rgb_t chosen = use_pal[pidx];
            indices_out[idx] = (uint8_t)pidx;
            if (preview) preview[idx] = chosen;
            double er = tr - (double)chosen.r;
            double eg = tg - (double)chosen.g;
            double eb = tb - (double)chosen.b;
            for (int t = 0; t < ntaps; t++) {
                int nx = x + taps[t].dx * dir;
                int ny = y + taps[t].dy;
                if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                    size_t ni = (size_t)ny * (size_t)w + (size_t)nx;
                    buf[ni * 3 + 0] += er * taps[t].w;
                    buf[ni * 3 + 1] += eg * taps[t].w;
                    buf[ni * 3 + 2] += eb * taps[t].w;
                }
            }
        }
    }
    free(buf);
    return 0;
}

int zxn_legacy_dither_indexed(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                              const char *mode, double error_clamp,
                              uint8_t *indices_out, zxn_image_t *preview_out)
{
    return legacy_indexed_or_nibble(img, pal, n, mode, error_clamp, 0, indices_out, preview_out);
}

int zxn_legacy_dither_nibble(const zxn_image_t *img, const zxn_rgb_t *pal, int n,
                             const char *mode, double error_clamp,
                             uint8_t *packed_out, uint8_t *nibbles_out,
                             zxn_image_t *preview_out)
{
    if (!img || !img->px || img->w <= 0 || img->h <= 0 || img->w % 2 != 0 || !packed_out)
        return -1;
    uint8_t *grid = nibbles_out ? nibbles_out : malloc((size_t)img->w * (size_t)img->h);
    if (!grid) return -1;
    int rc = legacy_indexed_or_nibble(img, pal, n, mode, error_clamp, 1, grid, preview_out);
    if (rc == 0) {
        int w = img->w, h = img->h, rb = w / 2;
        for (int y = 0; y < h; y++)
            for (int bx = 0; bx < rb; bx++) {
                uint8_t hi = (uint8_t)(grid[(size_t)y * (size_t)w + (size_t)bx * 2] & 0x0F);
                uint8_t lo = (uint8_t)(grid[(size_t)y * (size_t)w + (size_t)bx * 2 + 1] & 0x0F);
                packed_out[(size_t)y * (size_t)rb + (size_t)bx] = (uint8_t)((hi << 4) | lo);
            }
    }
    if (!nibbles_out) free(grid);
    return rc;
}

int zxn_legacy_dither_shr(const zxn_image_t *img, zxn_rgb_t c_paper, zxn_rgb_t c_ink,
                          const char *mode, double error_clamp,
                          uint8_t *bitmap_out, zxn_image_t *preview_out)
{
    const char *canon;
    int w = 512, h = 192;
    if (!img || !img->px || !bitmap_out || img->w != w || img->h != h ||
        !isfinite(error_clamp) || error_clamp < 0.0)
        return -1;
    canon = zxn_dither_canonical(mode);
    if (!canon) return -1;
    if (strcmp(canon, "none") != 0 && strcmp(canon, "bayer") != 0 &&
        strcmp(canon, "floyd-steinberg") != 0 && strcmp(canon, "atkinson") != 0)
        return -1;
    size_t total = (size_t)w * (size_t)h;
    uint8_t *bits = calloc(total, 1);
    if (!bits) return -1;
    zxn_rgb_t *preview = NULL;
    if (preview_out) {
        *preview_out = zxn_image_alloc(w, h);
        if (!preview_out->px) { free(bits); return -1; }
        preview = preview_out->px;
    }
    if (strcmp(canon, "none") == 0) {
        for (size_t i = 0; i < total; i++) {
            zxn_rgb_t p = img->px[i];
            if (sq_rgb_dist(p, c_ink) < sq_rgb_dist(p, c_paper)) {
                bits[i] = 1;
                if (preview) preview[i] = c_ink;
            } else {
                if (preview) preview[i] = c_paper;
            }
        }
    } else if (strcmp(canon, "bayer") == 0) {
        double abx = (double)c_ink.r - c_paper.r;
        double aby = (double)c_ink.g - c_paper.g;
        double abz = (double)c_ink.b - c_paper.b;
        double ab_len_sq = abx * abx + aby * aby + abz * abz;
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                zxn_rgb_t p = img->px[(size_t)y * (size_t)w + (size_t)x];
                double t = 0.0;
                if (ab_len_sq != 0.0) {
                    double apx = (double)p.r - c_paper.r;
                    double apy = (double)p.g - c_paper.g;
                    double apz = (double)p.b - c_paper.b;
                    t = (apx * abx + apy * aby + apz * abz) / ab_len_sq;
                    if (t < 0.0) t = 0.0;
                    else if (t > 1.0) t = 1.0;
                }
                double thr = ((double)BAYER8[y & 7][x & 7] + 0.5) / 64.0;
                if (t > thr) {
                    bits[(size_t)y * (size_t)w + (size_t)x] = 1;
                    if (preview) preview[(size_t)y * (size_t)w + (size_t)x] = c_ink;
                } else {
                    if (preview) preview[(size_t)y * (size_t)w + (size_t)x] = c_paper;
                }
            }
        }
    } else {
        const tap_t *taps;
        int ntaps;
        if (get_legacy_kernel(canon, &taps, &ntaps) != 0) {
            free(bits);
            if (preview_out) zxn_image_free(preview_out);
            return -1;
        }
        double *buf = malloc(total * 3 * sizeof(*buf));
        if (!buf) {
            free(bits);
            if (preview_out) zxn_image_free(preview_out);
            return -1;
        }
        for (size_t i = 0; i < total; i++) {
            buf[i * 3 + 0] = (double)img->px[i].r;
            buf[i * 3 + 1] = (double)img->px[i].g;
            buf[i * 3 + 2] = (double)img->px[i].b;
        }
        for (int y = 0; y < h; y++) {
            int dir = (y % 2 == 0) ? 1 : -1;
            int start = dir > 0 ? 0 : w - 1;
            int end = dir > 0 ? w : -1;
            for (int x = start; x != end; x += dir) {
                size_t idx = (size_t)y * (size_t)w + (size_t)x;
                zxn_rgb_t orig = img->px[idx];
                double tr = fmax((double)orig.r - error_clamp,
                                 fmin((double)orig.r + error_clamp, buf[idx * 3 + 0]));
                double tg = fmax((double)orig.g - error_clamp,
                                 fmin((double)orig.g + error_clamp, buf[idx * 3 + 1]));
                double tb = fmax((double)orig.b - error_clamp,
                                 fmin((double)orig.b + error_clamp, buf[idx * 3 + 2]));
                double dri = tr - c_ink.r, dgi = tg - c_ink.g, dbi = tb - c_ink.b;
                double drp = tr - c_paper.r, dgp = tg - c_paper.g, dbp = tb - c_paper.b;
                double dist_ink = dri * dri + dgi * dgi + dbi * dbi;
                double dist_paper = drp * drp + dgp * dgp + dbp * dbp;
                zxn_rgb_t chosen;
                double er, eg, eb;
                if (dist_ink < dist_paper) {
                    chosen = c_ink;
                    bits[idx] = 1;
                    er = dri; eg = dgi; eb = dbi;
                } else {
                    chosen = c_paper;
                    er = drp; eg = dgp; eb = dbp;
                }
                if (preview) preview[idx] = chosen;
                for (int k = 0; k < ntaps; k++) {
                    int nx = x + taps[k].dx * dir;
                    int ny = y + taps[k].dy;
                    if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                        size_t ni = (size_t)ny * (size_t)w + (size_t)nx;
                        buf[ni * 3 + 0] += er * taps[k].w;
                        buf[ni * 3 + 1] += eg * taps[k].w;
                        buf[ni * 3 + 2] += eb * taps[k].w;
                    }
                }
            }
        }
        free(buf);
    }
    for (int y = 0; y < h; y++) {
        for (int bx = 0; bx < 64; bx++) {
            uint8_t byte_val = 0;
            for (int dx = 0; dx < 8; dx++)
                if (bits[(size_t)y * (size_t)w + (size_t)(bx * 8 + dx)])
                    byte_val |= (uint8_t)(1u << (7 - dx));
            bitmap_out[(size_t)y * 64 + (size_t)bx] = byte_val;
        }
    }
    free(bits);
    return 0;
}

int zxn_legacy_dither_ordered_bayer(const zxn_image_t *img,
                                    const uint8_t *attr_scanlines_192x32,
                                    const zxn_attr_ctx_t *ctx, int use_bayer,
                                    uint8_t *bitmap_grid_out, zxn_image_t *preview_out)
{
    if (!img || !img->px || !attr_scanlines_192x32 || !ctx || !bitmap_grid_out ||
        img->w != 256 || img->h != 192)
        return -1;
    zxn_rgb_t *preview = NULL;
    if (preview_out) {
        *preview_out = zxn_image_alloc(256, 192);
        if (!preview_out->px) return -1;
        preview = preview_out->px;
    }
    for (int by = 0; by < 24; by++) {
        int y0 = by * 8;
        for (int bx = 0; bx < 32; bx++) {
            int x0 = bx * 8;
            uint8_t cell_bytes[8];
            for (int dy = 0; dy < 8; dy++) {
                int y = y0 + dy;
                zxn_rgb_t c_ink, c_paper;
                zxn_decode_attribute_colors(attr_scanlines_192x32[(size_t)y * 32 + (size_t)bx],
                                            ctx, &c_ink, &c_paper);
                double abx = (double)c_ink.r - c_paper.r;
                double aby = (double)c_ink.g - c_paper.g;
                double abz = (double)c_ink.b - c_paper.b;
                double ab_len_sq = abx * abx + aby * aby + abz * abz;
                uint8_t row_byte = 0;
                for (int dx = 0; dx < 8; dx++) {
                    zxn_rgb_t p = img->px[(size_t)y * 256 + (size_t)(x0 + dx)];
                    int use_ink;
                    if (!use_bayer) {
                        use_ink = sq_rgb_dist(p, c_ink) < sq_rgb_dist(p, c_paper);
                    } else {
                        double t = 0.0;
                        if (ab_len_sq != 0.0) {
                            double apx = (double)p.r - c_paper.r;
                            double apy = (double)p.g - c_paper.g;
                            double apz = (double)p.b - c_paper.b;
                            t = (apx * abx + apy * aby + apz * abz) / ab_len_sq;
                            if (t < 0.0) t = 0.0;
                            else if (t > 1.0) t = 1.0;
                        }
                        double thr = ((double)BAYER8[dy][dx] + 0.5) / 64.0;
                        use_ink = t > thr;
                    }
                    if (use_ink) {
                        row_byte |= (uint8_t)(1u << (7 - dx));
                        if (preview) preview[(size_t)y * 256 + (size_t)(x0 + dx)] = c_ink;
                    } else {
                        if (preview) preview[(size_t)y * 256 + (size_t)(x0 + dx)] = c_paper;
                    }
                }
                cell_bytes[dy] = row_byte;
            }
            memcpy(bitmap_grid_out + ((size_t)by * 32 + (size_t)bx) * 8, cell_bytes, 8);
        }
    }
    return 0;
}

int zxn_legacy_dither_error_diffusion(const zxn_image_t *img,
                                      const uint8_t *attr_scanlines_192x32,
                                      const zxn_attr_ctx_t *ctx, const char *kernel,
                                      double error_clamp,
                                      uint8_t *bitmap_grid_out, zxn_image_t *preview_out)
{
    const char *canon;
    const tap_t *taps;
    int ntaps;
    int w = 256, h = 192;
    if (!img || !img->px || !attr_scanlines_192x32 || !ctx || !bitmap_grid_out ||
        img->w != w || img->h != h || !isfinite(error_clamp) || error_clamp < 0.0)
        return -1;
    canon = zxn_dither_canonical(kernel);
    if (!canon) return -1;
    if (get_legacy_kernel(canon, &taps, &ntaps) != 0)
        return -1;
    size_t total = (size_t)w * (size_t)h;
    double *buf = malloc(total * 3 * sizeof(*buf));
    uint8_t *bit_plane = calloc(total, 1);
    zxn_rgb_t *cell_ink = malloc(total * sizeof(*cell_ink));
    zxn_rgb_t *cell_pap = malloc(total * sizeof(*cell_pap));
    if (!buf || !bit_plane || !cell_ink || !cell_pap) {
        free(buf); free(bit_plane); free(cell_ink); free(cell_pap);
        return -1;
    }
    for (size_t i = 0; i < total; i++) {
        buf[i * 3 + 0] = (double)img->px[i].r;
        buf[i * 3 + 1] = (double)img->px[i].g;
        buf[i * 3 + 2] = (double)img->px[i].b;
    }
    for (int y = 0; y < h; y++)
        for (int bx = 0; bx < 32; bx++) {
            zxn_rgb_t ci, cp;
            zxn_decode_attribute_colors(attr_scanlines_192x32[(size_t)y * 32 + (size_t)bx],
                                        ctx, &ci, &cp);
            for (int dx = 0; dx < 8; dx++) {
                cell_ink[(size_t)y * 256 + (size_t)(bx * 8 + dx)] = ci;
                cell_pap[(size_t)y * 256 + (size_t)(bx * 8 + dx)] = cp;
            }
        }
    zxn_rgb_t *preview = NULL;
    if (preview_out) {
        *preview_out = zxn_image_alloc(w, h);
        if (!preview_out->px) {
            free(buf); free(bit_plane); free(cell_ink); free(cell_pap);
            return -1;
        }
        preview = preview_out->px;
    }
    for (int y = 0; y < h; y++) {
        int dir = (y % 2 == 0) ? 1 : -1;
        int start = dir > 0 ? 0 : w - 1;
        int end = dir > 0 ? w : -1;
        for (int x = start; x != end; x += dir) {
            size_t idx = (size_t)y * (size_t)w + (size_t)x;
            zxn_rgb_t orig = img->px[idx];
            double tr = fmax((double)orig.r - error_clamp,
                             fmin((double)orig.r + error_clamp, buf[idx * 3 + 0]));
            double tg = fmax((double)orig.g - error_clamp,
                             fmin((double)orig.g + error_clamp, buf[idx * 3 + 1]));
            double tb = fmax((double)orig.b - error_clamp,
                             fmin((double)orig.b + error_clamp, buf[idx * 3 + 2]));
            zxn_rgb_t ci = cell_ink[idx];
            zxn_rgb_t cp = cell_pap[idx];
            double dri = tr - ci.r, dgi = tg - ci.g, dbi = tb - ci.b;
            double drp = tr - cp.r, dgp = tg - cp.g, dbp = tb - cp.b;
            double dist_ink = dri * dri + dgi * dgi + dbi * dbi;
            double dist_paper = drp * drp + dgp * dgp + dbp * dbp;
            zxn_rgb_t chosen;
            double er, eg, eb;
            if (dist_ink < dist_paper) {
                chosen = ci;
                bit_plane[idx] = 1;
                er = dri; eg = dgi; eb = dbi;
            } else {
                chosen = cp;
                er = drp; eg = dgp; eb = dbp;
            }
            if (preview) preview[idx] = chosen;
            for (int k = 0; k < ntaps; k++) {
                int nx = x + taps[k].dx * dir;
                int ny = y + taps[k].dy;
                if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                    size_t ni = (size_t)ny * (size_t)w + (size_t)nx;
                    buf[ni * 3 + 0] += er * taps[k].w;
                    buf[ni * 3 + 1] += eg * taps[k].w;
                    buf[ni * 3 + 2] += eb * taps[k].w;
                }
            }
        }
    }
    for (int by = 0; by < 24; by++) {
        int y0 = by * 8;
        for (int bx = 0; bx < 32; bx++) {
            int x0 = bx * 8;
            for (int dy = 0; dy < 8; dy++) {
                uint8_t row_byte = 0;
                for (int dx = 0; dx < 8; dx++)
                    if (bit_plane[(size_t)(y0 + dy) * 256 + (size_t)(x0 + dx)])
                        row_byte |= (uint8_t)(1u << (7 - dx));
                bitmap_grid_out[((size_t)by * 32 + (size_t)bx) * 8 + (size_t)dy] = row_byte;
            }
        }
    }
    free(buf);
    free(bit_plane);
    free(cell_ink);
    free(cell_pap);
    return 0;
}

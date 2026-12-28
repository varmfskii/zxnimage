#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void zxn_attr_ctx_init(zxn_attr_ctx_t *ctx)
{
    if (!ctx) return;
    memset(ctx, 0, sizeof(*ctx));
    zxn_rgb_t black = {0, 0, 0};
    zxn_classic_16_palette(ctx->palette_16, black);
}

void zxn_attr_ctx_init_bright(zxn_attr_ctx_t *ctx, zxn_rgb_t bright_black)
{
    if (!ctx) return;
    memset(ctx, 0, sizeof(*ctx));
    zxn_classic_16_palette(ctx->palette_16, bright_black);
}

double zxn_point_segment_sq_dist(zxn_rgb_t p, zxn_rgb_t a, zxn_rgb_t b)
{
    double abx = (double)b.r - a.r;
    double aby = (double)b.g - a.g;
    double abz = (double)b.b - a.b;
    double ab_len_sq = abx * abx + aby * aby + abz * abz;
    double apx = (double)p.r - a.r;
    double apy = (double)p.g - a.g;
    double apz = (double)p.b - a.b;
    if (ab_len_sq == 0.0)
        return apx * apx + apy * apy + apz * apz;
    double t = (apx * abx + apy * aby + apz * abz) / ab_len_sq;
    if (t < 0.0) t = 0.0;
    else if (t > 1.0) t = 1.0;
    double dx = apx - t * abx;
    double dy = apy - t * aby;
    double dz = apz - t * abz;
    return dx * dx + dy * dy + dz * dz;
}

static int same_rgb(zxn_rgb_t a, zxn_rgb_t b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

int zxn_find_unconstrained_best_pairs(const zxn_image_t *helper, int mode_8x1,
                                      zxn_pair_t *out)
{
    if (!helper || !helper->px || !out || helper->w != 256 || helper->h != 192)
        return -1;
    /* frequency in first-appearance order */
    zxn_rgb_t freq_colors[512];
    double freq_counts[512];
    int nf = 0;
    for (int y = 0; y < helper->h; y++) {
        for (int x = 0; x < helper->w; x++) {
            zxn_rgb_t c = helper->px[(size_t)y * (size_t)helper->w + (size_t)x];
            int found = -1;
            for (int k = 0; k < nf; k++)
                if (same_rgb(freq_colors[k], c)) { found = k; break; }
            if (found < 0) { freq_colors[nf] = c; freq_counts[nf] = 1.0; nf++; }
            else freq_counts[found] += 1.0;
        }
    }
    int order[512];
    for (int i = 0; i < nf; i++) order[i] = i;
    for (int i = 1; i < nf; i++) {
        int cur = order[i], j = i;
        while (j > 0 && freq_counts[order[j - 1]] < freq_counts[cur]) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = cur;
    }
    int ntop = nf < 96 ? nf : 96;
    zxn_rgb_t top_colors[96];
    for (int i = 0; i < ntop; i++) top_colors[i] = freq_colors[order[i]];
    if (ntop == 0) {
        top_colors[0] = (zxn_rgb_t){0, 0, 0};
        ntop = 1;
    }

    int by_count = mode_8x1 ? 192 : 24;
    int out_i = 0;
    zxn_rgb_t cell_px[64];
    zxn_rgb_t local[256];
    for (int by = 0; by < by_count; by++) {
        for (int bx = 0; bx < 32; bx++) {
            int npx = 0;
            if (mode_8x1) {
                int y = by;
                for (int dx = 0; dx < 8; dx++)
                    cell_px[npx++] = helper->px[(size_t)y * 256 + (size_t)(bx * 8 + dx)];
            } else {
                int y0 = by * 8;
                for (int dy = 0; dy < 8; dy++)
                    for (int dx = 0; dx < 8; dx++)
                        cell_px[npx++] = helper->px[(size_t)(y0 + dy) * 256 + (size_t)(bx * 8 + dx)];
            }
            zxn_rgb_t uniq[64];
            int nu = 0;
            for (int i = 0; i < npx; i++) {
                int dup = 0;
                for (int k = 0; k < nu; k++)
                    if (same_rgb(uniq[k], cell_px[i])) { dup = 1; break; }
                if (!dup) uniq[nu++] = cell_px[i];
            }
            if (nu == 1) {
                out[out_i++] = (zxn_pair_t){uniq[0], uniq[0], 0.0, npx};
                continue;
            }
            int nl = 0;
            for (int i = 0; i < nu; i++) local[nl++] = uniq[i];
            for (int i = 0; i < ntop; i++) {
                int dup = 0;
                for (int k = 0; k < nl; k++)
                    if (same_rgb(local[k], top_colors[i])) { dup = 1; break; }
                if (!dup) local[nl++] = top_colors[i];
                if (nl >= 24) break;
            }
            zxn_rgb_t best_a = local[0];
            zxn_rgb_t best_b = nl > 1 ? local[1] : local[0];
            double best_err = DBL_MAX;
            for (int i = 0; i < nl; i++) {
                for (int j = i + 1; j < nl; j++) {
                    double err = 0.0;
                    for (int k = 0; k < npx; k++) {
                        err += zxn_point_segment_sq_dist(cell_px[k], local[i], local[j]);
                        if (err >= best_err) break;
                    }
                    if (err < best_err) {
                        best_err = err;
                        best_a = local[i];
                        best_b = local[j];
                    }
                }
            }
            int lum_a = zxn_luma(best_a);
            int lum_b = zxn_luma(best_b);
            zxn_pair_t pr;
            if (lum_a <= lum_b) { pr.paper = best_a; pr.ink = best_b; }
            else { pr.paper = best_b; pr.ink = best_a; }
            pr.error = best_err;
            pr.weight = npx;
            out[out_i++] = pr;
        }
    }
    return 0;
}

uint8_t zxn_choose_shr_two_colors(const zxn_image_t *img, const zxn_attr_ctx_t *ctx,
                                  zxn_rgb_t *c_paper, zxn_rgb_t *c_ink)
{
    if (!img || !img->px || !ctx || !c_paper || !c_ink || img->w != 512 || img->h != 192)
        return 0x38;
    *c_paper = (zxn_rgb_t){215, 215, 215};
    *c_ink = (zxn_rgb_t){0, 0, 0};
    size_t npx = (size_t)512 * 192;
    zxn_rgb_t *all_pixels = malloc(npx * sizeof(*all_pixels));
    zxn_rgb_t *uniq = malloc(512 * sizeof(*uniq));
    if (!all_pixels || !uniq) {
        free(all_pixels); free(uniq);
        return 0x38;
    }
    for (size_t i = 0; i < npx; i++)
        all_pixels[i] = zxn_quantize_9bit(img->px[i]);

    uint8_t best_attr = 0x38;
    zxn_rgb_t best_ink, best_paper;
    double best_err = DBL_MAX;

    if (ctx->ulaplus) {
        best_ink = ctx->ulaplus_palette_64[0];
        best_paper = ctx->ulaplus_palette_64[15];
        for (int clut = 0; clut < 4; clut++) {
            int base = clut * 16;
            int flash_bit = (clut >> 1) & 1;
            int bright_bit = clut & 1;
            for (int paper = 0; paper < 8; paper++) {
                zxn_rgb_t cp = ctx->ulaplus_palette_64[base + 8 + paper];
                for (int ink = 0; ink < 8; ink++) {
                    zxn_rgb_t ci = ctx->ulaplus_palette_64[base + ink];
                    if (same_rgb(ci, cp)) continue;
                    double err = 0.0;
                    for (size_t k = 0; k < npx; k++) {
                        err += zxn_point_segment_sq_dist(all_pixels[k], ci, cp);
                        if (err >= best_err) break;
                    }
                    if (err < best_err) {
                        best_err = err;
                        best_ink = ci;
                        best_paper = cp;
                        best_attr = (uint8_t)((flash_bit << 7) | (bright_bit << 6) | (paper << 3) | ink);
                    }
                }
            }
        }
        *c_paper = best_paper;
        *c_ink = best_ink;
        free(all_pixels); free(uniq);
        return best_attr;
    }

    if (!ctx->ulanext) {
        best_ink = ctx->palette_16[0];
        best_paper = ctx->palette_16[7];
        for (int bright = 0; bright < 2; bright++) {
            int offset = bright ? 8 : 0;
            for (int paper = 0; paper < 8; paper++) {
                zxn_rgb_t cp = ctx->palette_16[offset + paper];
                for (int ink = 0; ink < 8; ink++) {
                    if (ink == paper) continue;
                    zxn_rgb_t ci = ctx->palette_16[offset + ink];
                    double err = 0.0;
                    for (size_t k = 0; k < npx; k++) {
                        err += zxn_point_segment_sq_dist(all_pixels[k], ci, cp);
                        if (err >= best_err) break;
                    }
                    if (err < best_err) {
                        best_err = err;
                        best_ink = ci;
                        best_paper = cp;
                        best_attr = (uint8_t)((bright << 6) | (paper << 3) | ink);
                    }
                }
            }
        }
        *c_paper = best_paper;
        *c_ink = best_ink;
        free(all_pixels); free(uniq);
        return best_attr;
    }

    /* ULANext banks: pool of bank colours plus top image colours */
    int nu = 0;
    int n_pap_ctx = ctx->paper_bank ? ctx->paper_n : 0;
    int n_ink_ctx = ctx->ink_bank ? ctx->ink_n : 0;
    for (int i = 0; i < n_pap_ctx; i++) {
        zxn_rgb_t q = zxn_quantize_9bit(ctx->paper_bank[i]);
        int dup = 0;
        for (int k = 0; k < nu; k++) if (same_rgb(uniq[k], q)) { dup = 1; break; }
        if (!dup && nu < 512) uniq[nu++] = q;
    }
    for (int i = 0; i < n_ink_ctx; i++) {
        zxn_rgb_t q = zxn_quantize_9bit(ctx->ink_bank[i]);
        int dup = 0;
        for (int k = 0; k < nu; k++) if (same_rgb(uniq[k], q)) { dup = 1; break; }
        if (!dup && nu < 512) uniq[nu++] = q;
    }
    if (nu < 2) {
        uniq[0] = (zxn_rgb_t){0, 0, 0};
        uniq[1] = (zxn_rgb_t){255, 255, 255};
        nu = 2;
    }
    /* frequency of image colours */
    zxn_rgb_t fcol[512];
    double fcnt[512];
    int nf = 0;
    for (size_t k = 0; k < npx; k++) {
        int found = -1;
        for (int i = 0; i < nf; i++)
            if (same_rgb(fcol[i], all_pixels[k])) { found = i; break; }
        if (found < 0) { fcol[nf] = all_pixels[k]; fcnt[nf] = 1.0; nf++; }
        else fcnt[found] += 1.0;
    }
    int fo[512];
    for (int i = 0; i < nf; i++) fo[i] = i;
    for (int i = 1; i < nf; i++) {
        int cur = fo[i], j = i;
        while (j > 0 && fcnt[fo[j - 1]] < fcnt[cur]) { fo[j] = fo[j - 1]; j--; }
        fo[j] = cur;
    }
    int ntop = nf < 32 ? nf : 32;
    zxn_rgb_t pool[128];
    int npool = 0;
    int ncan = nu < 32 ? nu : 32;
    for (int i = 0; i < ncan; i++) pool[npool++] = uniq[i];
    for (int i = 0; i < ntop; i++) {
        int dup = 0;
        for (int k = 0; k < npool; k++) if (same_rgb(pool[k], fcol[fo[i]])) { dup = 1; break; }
        if (!dup && npool < 128) pool[npool++] = fcol[fo[i]];
    }
    zxn_rgb_t best_a = pool[0];
    zxn_rgb_t best_b = npool > 1 ? pool[1] : pool[0];
    best_err = DBL_MAX;
    for (int i = 0; i < npool; i++) {
        for (int j = i + 1; j < npool; j++) {
            double err = 0.0;
            for (size_t k = 0; k < npx; k++) {
                err += zxn_point_segment_sq_dist(all_pixels[k], pool[i], pool[j]);
                if (err >= best_err) break;
            }
            if (err < best_err) {
                best_err = err;
                best_a = pool[i];
                best_b = pool[j];
            }
        }
    }
    int lum_a = zxn_luma(best_a), lum_b = zxn_luma(best_b);
    if (lum_a <= lum_b) { *c_paper = best_a; *c_ink = best_b; }
    else { *c_paper = best_b; *c_ink = best_a; }
    free(all_pixels); free(uniq);
    return 0x38;
}

void zxn_decode_attribute_colors(uint8_t attr_byte, const zxn_attr_ctx_t *ctx,
                                 zxn_rgb_t *ink, zxn_rgb_t *paper)
{
    zxn_rgb_t ci = {0, 0, 0}, cp = {0, 0, 0};
    zxn_rgb_t black = {0, 0, 0};
    if (ctx) {
        if (ctx->ulaplus) {
            int clut = ((attr_byte >> 6) & 3) * 16;
            int paper_idx = (attr_byte >> 3) & 7;
            int ink_idx = attr_byte & 7;
            ci = ctx->ulaplus_palette_64[clut + ink_idx];
            cp = ctx->ulaplus_palette_64[clut + 8 + paper_idx];
        } else if (!ctx->ulanext) {
            int bright = (attr_byte & 0x40) ? 8 : 0;
            int paper_idx = (attr_byte >> 3) & 7;
            int ink_idx = attr_byte & 7;
            ci = ctx->palette_16[bright + ink_idx];
            cp = ctx->palette_16[bright + paper_idx];
        } else {
            int n_ink, n_pap;
            if (zxn_ulanext_tier(ctx->mask, &n_ink, &n_pap) == 0) {
                if (ctx->mask == 0xFF) {
                    cp = (ctx->paper_bank && ctx->paper_n > 0) ? ctx->paper_bank[0] : black;
                    ci = (ctx->ink_bank && ctx->ink_n > 0) ?
                         ctx->ink_bank[attr_byte % ctx->ink_n] : black;
                } else {
                    int shift = 0;
                    int m = n_ink;
                    while (m > 1) { shift++; m >>= 1; }
                    int ink_idx = attr_byte & ctx->mask;
                    int paper_idx = (attr_byte >> shift) & (n_pap - 1);
                    ci = (ctx->ink_bank && ctx->ink_n > 0) ?
                         ctx->ink_bank[ink_idx % ctx->ink_n] : black;
                    cp = (ctx->paper_bank && ctx->paper_n > 0) ?
                         ctx->paper_bank[paper_idx % ctx->paper_n] : black;
                }
            }
        }
    }
    if (ink) *ink = ci;
    if (paper) *paper = cp;
}

typedef struct {
    uint8_t attr;
    zxn_rgb_t ink, paper;
} attr_cand_t;

int zxn_choose_attributes(const zxn_image_t *img, const zxn_attr_ctx_t *ctx,
                          int mode_8x1, uint8_t *attrs_out)
{
    if (!img || !img->px || !ctx || !attrs_out || img->w != 256 || img->h != 192)
        return -1;
    attr_cand_t cands[256];
    int nc = 0;
    zxn_rgb_t black = {0, 0, 0};

    if (ctx->ulanext) {
        int n_ink, n_pap;
        if (zxn_ulanext_tier(ctx->mask, &n_ink, &n_pap) != 0)
            return -1;
        if (ctx->mask == 0xFF) {
            zxn_rgb_t cp = (ctx->paper_bank && ctx->paper_n > 0) ? ctx->paper_bank[0] : black;
            for (int attr = 0; attr < 256; attr++) {
                zxn_rgb_t ci = (ctx->ink_bank && ctx->ink_n > 0) ?
                               ctx->ink_bank[attr % ctx->ink_n] : black;
                cands[nc++] = (attr_cand_t){(uint8_t)attr, ci, cp};
            }
        } else {
            int shift = 0, m = n_ink;
            while (m > 1) { shift++; m >>= 1; }
            for (int attr = 0; attr < 256; attr++) {
                int ii = attr & ctx->mask;
                int pp = (attr >> shift) & (n_pap - 1);
                zxn_rgb_t ci = (ctx->ink_bank && ctx->ink_n > 0) ?
                               ctx->ink_bank[ii % ctx->ink_n] : black;
                zxn_rgb_t cp = (ctx->paper_bank && ctx->paper_n > 0) ?
                               ctx->paper_bank[pp % ctx->paper_n] : black;
                cands[nc++] = (attr_cand_t){(uint8_t)attr, ci, cp};
            }
        }
    } else if (ctx->ulaplus) {
        for (int attr = 0; attr < 256; attr++) {
            int clut = ((attr >> 6) & 3) * 16;
            int paper = (attr >> 3) & 7;
            int ink = attr & 7;
            zxn_rgb_t ci = ctx->ulaplus_palette_64[clut + ink];
            zxn_rgb_t cp = ctx->ulaplus_palette_64[clut + 8 + paper];
            if (!same_rgb(ci, cp))
                cands[nc++] = (attr_cand_t){(uint8_t)attr, ci, cp};
        }
    } else {
        for (int bright = 0; bright < 2; bright++) {
            int offset = bright ? 8 : 0;
            for (int paper = 0; paper < 8; paper++) {
                zxn_rgb_t cp = ctx->palette_16[offset + paper];
                for (int ink = 0; ink < 8; ink++) {
                    if (ink == paper) continue;
                    zxn_rgb_t ci = ctx->palette_16[offset + ink];
                    uint8_t attr = (uint8_t)((bright << 6) | (paper << 3) | ink);
                    cands[nc++] = (attr_cand_t){attr, ci, cp};
                }
            }
        }
    }
    if (nc == 0)
        return -1;

    int rows = mode_8x1 ? 192 : 24;
    for (int by = 0; by < rows; by++) {
        for (int bx = 0; bx < 32; bx++) {
            zxn_rgb_t cell[64];
            int npx = 0;
            if (mode_8x1) {
                int y = by;
                for (int dx = 0; dx < 8; dx++)
                    cell[npx++] = img->px[(size_t)y * 256 + (size_t)(bx * 8 + dx)];
            } else {
                int y0 = by * 8;
                for (int dy = 0; dy < 8; dy++)
                    for (int dx = 0; dx < 8; dx++)
                        cell[npx++] = img->px[(size_t)(y0 + dy) * 256 + (size_t)(bx * 8 + dx)];
            }
            uint8_t best_attr = cands[0].attr;
            double best_sum = DBL_MAX;
            for (int c = 0; c < nc; c++) {
                double total = 0.0;
                for (int k = 0; k < npx; k++) {
                    total += zxn_point_segment_sq_dist(cell[k], cands[c].ink, cands[c].paper);
                    if (total >= best_sum) break;
                }
                if (total < best_sum) {
                    best_sum = total;
                    best_attr = cands[c].attr;
                }
            }
            attrs_out[(size_t)by * 32 + (size_t)bx] = best_attr;
        }
    }
    return rows;
}

int zxn_expand_attributes_to_scanlines(const uint8_t *attrs, int rows,
                                       int mode_8x1, uint8_t *out_192x32)
{
    if (!attrs || !out_192x32)
        return -1;
    if (mode_8x1) {
        if (rows != 192) return -1;
        memcpy(out_192x32, attrs, 192 * 32);
        return 0;
    }
    if (rows != 24) return -1;
    for (int y = 0; y < 192; y++)
        memcpy(out_192x32 + (size_t)y * 32, attrs + (size_t)(y / 8) * 32, 32);
    return 0;
}

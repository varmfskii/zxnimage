#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

uint8_t choose_shr_colors(const rgb_t *img, const zxn_attr_ctx_t *ctx,
                                  rgba_t *c_paper, rgba_t *c_ink)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "choose_shr_colors(img=%p, ctx=%p, c_paper=%p, c_ink=%p)\n",
                (const void *)img,
                (const void *)ctx,
                (const void *)c_paper,
                (const void *)c_ink);
    if (!img || !img->dat || !ctx || !c_paper || !c_ink || img->x != 512 || img->y != 192)
        return 0x38;
    *c_paper = (rgba_t){.p = {215, 215, 215, 255}};
    *c_ink = (rgba_t){.p = {0, 0, 0, 255}};
    size_t npx = (size_t)512 * 192;
    rgba_t *all_pixels = malloc(npx * sizeof(*all_pixels));
    rgba_t *uniq = malloc(512 * sizeof(*uniq));
    if (!all_pixels || !uniq) {
        free(all_pixels); free(uniq);
        return 0x38;
    }
    for (size_t i = 0; i < npx; i++)
        all_pixels[i] = quantize_9bit(img->dat[0][i]);

    uint8_t best_attr = 0x38;
    rgba_t best_ink, best_paper;
    double best_err = DBL_MAX;

    if (ctx->ulaplus) {
        best_ink = ctx->ulaplus_palette_64.dat[0];
        best_paper = ctx->ulaplus_palette_64.dat[15];
        for (int clut = 0; clut < 4; clut++) {
            int base = clut * 16;
            int flash_bit = (clut >> 1) & 1;
            int bright_bit = clut & 1;
            for (int paper = 0; paper < 8; paper++) {
                rgba_t cp = ctx->ulaplus_palette_64.dat[base + 8 + paper];
                for (int ink = 0; ink < 8; ink++) {
                    rgba_t ci = ctx->ulaplus_palette_64.dat[base + ink];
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
        best_ink = ctx->palette_16.dat[0];
        best_paper = ctx->palette_16.dat[7];
        for (int bright = 0; bright < 2; bright++) {
            int offset = bright ? 8 : 0;
            for (int paper = 0; paper < 8; paper++) {
                rgba_t cp = ctx->palette_16.dat[offset + paper];
                for (int ink = 0; ink < 8; ink++) {
                    if (ink == paper) continue;
                    rgba_t ci = ctx->palette_16.dat[offset + ink];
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
    int n_pap_ctx = ctx->paper_bank.dat ? ctx->paper_bank.l : 0;
    int n_ink_ctx = ctx->ink_bank.dat ? ctx->ink_bank.l : 0;
    for (int i = 0; i < n_pap_ctx; i++) {
        rgba_t q = quantize_9bit(ctx->paper_bank.dat[i]);
        int dup = 0;
        for (int k = 0; k < nu; k++) if (same_rgb(uniq[k], q)) { dup = 1; break; }
        if (!dup && nu < 512) uniq[nu++] = q;
    }
    for (int i = 0; i < n_ink_ctx; i++) {
        rgba_t q = quantize_9bit(ctx->ink_bank.dat[i]);
        int dup = 0;
        for (int k = 0; k < nu; k++) if (same_rgb(uniq[k], q)) { dup = 1; break; }
        if (!dup && nu < 512) uniq[nu++] = q;
    }
    if (nu < 2) {
        uniq[0] = (rgba_t){.p = {0, 0, 0, 255}};
        uniq[1] = (rgba_t){.p = {255, 255, 255, 255}};
        nu = 2;
    }
    /* frequency of image colours */
    rgba_t fcol[512];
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
    rgba_t pool[128];
    int npool = 0;
    int ncan = nu < 32 ? nu : 32;
    for (int i = 0; i < ncan; i++) pool[npool++] = uniq[i];
    for (int i = 0; i < ntop; i++) {
        int dup = 0;
        for (int k = 0; k < npool; k++) if (same_rgb(pool[k], fcol[fo[i]])) { dup = 1; break; }
        if (!dup && npool < 128) pool[npool++] = fcol[fo[i]];
    }
    rgba_t best_a = pool[0];
    rgba_t best_b = npool > 1 ? pool[1] : pool[0];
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
    int lum_a = luma(best_a), lum_b = luma(best_b);
    if (lum_a <= lum_b) { *c_paper = best_a; *c_ink = best_b; }
    else { *c_paper = best_b; *c_ink = best_a; }
    free(all_pixels); free(uniq);
    return 0x38;
}

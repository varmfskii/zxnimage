#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int choose_attributes(const rgb_t *img, const zxn_attr_ctx_t *ctx,
                          int mode_8x1, uint8_t *attrs_out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "choose_attributes(img=%p, ctx=%p, mode_8x1=%d, attrs_out=%p)\n",
                (const void *)img,
                (const void *)ctx,
                mode_8x1,
                (const void *)attrs_out);
    if (!img || !img->dat || !ctx || !attrs_out || img->x != 256 || img->y != 192)
        return -1;
    attr_cand_t cands[256];
    int nc = 0;
    rgba_t black = {.p = {0, 0, 0, 255}};

    if (ctx->ulanext) {
        int n_ink, n_pap;
        if (ulanext_tier(ctx->mask, &n_ink, &n_pap) != 0)
            return -1;
        if (ctx->mask == 0xFF) {
            rgba_t cp = (ctx->paper_bank.dat && ctx->paper_bank.l > 0) ? ctx->paper_bank.dat[0] : black;
            for (int attr = 0; attr < 256; attr++) {
                rgba_t ci = (ctx->ink_bank.dat && ctx->ink_bank.l > 0) ?
                               ctx->ink_bank.dat[attr % ctx->ink_bank.l] : black;
                cands[nc++] = (attr_cand_t){(uint8_t)attr, ci, cp};
            }
        } else {
            int shift = 0, m = n_ink;
            while (m > 1) { shift++; m >>= 1; }
            for (int attr = 0; attr < 256; attr++) {
                int ii = attr & ctx->mask;
                int pp = (attr >> shift) & (n_pap - 1);
                rgba_t ci = (ctx->ink_bank.dat && ctx->ink_bank.l > 0) ?
                               ctx->ink_bank.dat[ii % ctx->ink_bank.l] : black;
                rgba_t cp = (ctx->paper_bank.dat && ctx->paper_bank.l > 0) ?
                               ctx->paper_bank.dat[pp % ctx->paper_bank.l] : black;
                cands[nc++] = (attr_cand_t){(uint8_t)attr, ci, cp};
            }
        }
    } else if (ctx->ulaplus) {
        for (int attr = 0; attr < 256; attr++) {
            int clut = ((attr >> 6) & 3) * 16;
            int paper = (attr >> 3) & 7;
            int ink = attr & 7;
            rgba_t ci = ctx->ulaplus_palette_64.dat[clut + ink];
            rgba_t cp = ctx->ulaplus_palette_64.dat[clut + 8 + paper];
            if (!same_rgb(ci, cp))
                cands[nc++] = (attr_cand_t){(uint8_t)attr, ci, cp};
        }
    } else {
        for (int bright = 0; bright < 2; bright++) {
            int offset = bright ? 8 : 0;
            for (int paper = 0; paper < 8; paper++) {
                rgba_t cp = ctx->palette_16.dat[offset + paper];
                for (int ink = 0; ink < 8; ink++) {
                    if (ink == paper) continue;
                    rgba_t ci = ctx->palette_16.dat[offset + ink];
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
            rgba_t cell[64];
            int npx = 0;
            if (mode_8x1) {
                int y = by;
                for (int dx = 0; dx < 8; dx++)
                    cell[npx++] = img->dat[0][(size_t)y * 256 + (size_t)(bx * 8 + dx)];
            } else {
                int y0 = by * 8;
                for (int dy = 0; dy < 8; dy++)
                    for (int dx = 0; dx < 8; dx++)
                        cell[npx++] = img->dat[0][(size_t)(y0 + dy) * 256 + (size_t)(bx * 8 + dx)];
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

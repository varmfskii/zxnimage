#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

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

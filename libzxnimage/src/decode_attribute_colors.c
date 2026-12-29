#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void decode_attribute_colors(uint8_t attr_byte, const zxn_attr_ctx_t *ctx,
                                 rgba_t *ink, rgba_t *paper)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "decode_attribute_colors(attr_byte=%u, ctx=%p, ink=%p, paper=%p)\n",
                (unsigned)attr_byte,
                (const void *)ctx,
                (const void *)ink,
                (const void *)paper);
    rgba_t ci = {.p = {0, 0, 0, 255}}, cp = {.p = {0, 0, 0, 255}};
    rgba_t black = {.p = {0, 0, 0, 255}};
    if (ctx) {
        if (ctx->ulaplus) {
            int clut = ((attr_byte >> 6) & 3) * 16;
            int paper_idx = (attr_byte >> 3) & 7;
            int ink_idx = attr_byte & 7;
            ci = ctx->ulaplus_palette_64.dat[clut + ink_idx];
            cp = ctx->ulaplus_palette_64.dat[clut + 8 + paper_idx];
        } else if (!ctx->ulanext) {
            int bright = (attr_byte & 0x40) ? 8 : 0;
            int paper_idx = (attr_byte >> 3) & 7;
            int ink_idx = attr_byte & 7;
            ci = ctx->palette_16.dat[bright + ink_idx];
            cp = ctx->palette_16.dat[bright + paper_idx];
        } else {
            int n_ink, n_pap;
            if (ulanext_tier(ctx->mask, &n_ink, &n_pap) == 0) {
                if (ctx->mask == 0xFF) {
                    cp = (ctx->paper_bank.dat && ctx->paper_bank.l > 0) ? ctx->paper_bank.dat[0] : black;
                    ci = (ctx->ink_bank.dat && ctx->ink_bank.l > 0) ?
                         ctx->ink_bank.dat[attr_byte % ctx->ink_bank.l] : black;
                } else {
                    int shift = 0;
                    int m = n_ink;
                    while (m > 1) { shift++; m >>= 1; }
                    int ink_idx = attr_byte & ctx->mask;
                    int paper_idx = (attr_byte >> shift) & (n_pap - 1);
                    ci = (ctx->ink_bank.dat && ctx->ink_bank.l > 0) ?
                         ctx->ink_bank.dat[ink_idx % ctx->ink_bank.l] : black;
                    cp = (ctx->paper_bank.dat && ctx->paper_bank.l > 0) ?
                         ctx->paper_bank.dat[paper_idx % ctx->paper_bank.l] : black;
                }
            }
        }
    }
    if (ink) *ink = ci;
    if (paper) *paper = cp;
}

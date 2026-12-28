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

int same_rgb(zxn_rgb_t a, zxn_rgb_t b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

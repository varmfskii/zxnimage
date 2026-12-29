#include "zxn_internal.h"
#include <stdlib.h>
#include <string.h>

int attr_ctx_init(zxn_attr_ctx_t *ctx)
{
    if (get_verbose() > 1)
        fprintf(stderr, "attr_ctx_init(ctx=%p)\n", (const void *)ctx);
    rgba_t black = {.p = {0, 0, 0, 255}};
    if (!ctx)
        return -1;
    memset(ctx, 0, sizeof(*ctx));
    ctx->palette_16 = new_pal(16);
    if (!ctx->palette_16.dat)
        return -1;
    classic_16_palette(ctx->palette_16.dat, black);
    return 0;
}

int attr_ctx_init_bright(zxn_attr_ctx_t *ctx, rgba_t bright_black)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "attr_ctx_init_bright(ctx=%p, bright_black=0x%08x)\n",
                (const void *)ctx,
                bright_black.rgba);
    if (!ctx)
        return -1;
    memset(ctx, 0, sizeof(*ctx));
    ctx->palette_16 = new_pal(16);
    if (!ctx->palette_16.dat)
        return -1;
    classic_16_palette(ctx->palette_16.dat, bright_black);
    return 0;
}

void attr_ctx_free(zxn_attr_ctx_t *ctx)
{
    if (get_verbose() > 1)
        fprintf(stderr, "attr_ctx_free(ctx=%p)\n", (const void *)ctx);
    if (!ctx)
        return;
    free_pal(ctx->palette_16);
    free_pal(ctx->ulaplus_palette_64);
    memset(ctx, 0, sizeof(*ctx));
}

int same_rgb(rgba_t a, rgba_t b)
{
    return a.p[R] == b.p[R] && a.p[G] == b.p[G] && a.p[B] == b.p[B];
}

#include "retro_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int build_indexed_palette(const rgb_t *img, int size, rgba_t *out, int *out_n)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "build_indexed_palette(img=%p, size=%d, out=%p, out_n=%p)\n",
                (const void *)img,
                size,
                (const void *)out,
                (const void *)out_n);
    int count = size;
    mitem_t items[512];
    int order[512];
    int n;
    if (count < 2) count = 2;
    if (count > RETRO_MAX_PALETTE_SIZE) count = RETRO_MAX_PALETTE_SIZE;
    if (!out || !out_n) return -1;
    n = build_items_9bit(img, items);
    build_ranked_items(items, n, order);
    int pn = 0;
    for (int i = 0; i < n && pn < count; i++) {
        rgba_t c = items[order[i]].rgb;
        if (!rgb_in_list(out, pn, c))
            out[pn++] = c;
    }
    while (pn < count)
        out[pn++] = (rgba_t){.p = {0, 0, 0, 255}};
    *out_n = pn;
    return 0;
}

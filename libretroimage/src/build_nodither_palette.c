#include "retro_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int build_nodither_palette(const rgb_t *img, int size, rgba_t *out, int *out_n)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "build_nodither_palette(img=%p, size=%d, out=%p, out_n=%p)\n",
                (const void *)img,
                size,
                (const void *)out,
                (const void *)out_n);
    int count = size;
    mitem_t items[512];
    mbox_t boxes[512];
    int order[512];
    if (!out || !out_n) return -1;
    if (count < 2) count = 2;
    if (count > RETRO_MAX_PALETTE_COLORS) count = RETRO_MAX_PALETTE_COLORS;
    int n = build_items_9bit(img, items);
    if (n == 0) {
        for (int i = 0; i < count; i++) out[i] = (rgba_t){.p = {0, 0, 0, 255}};
        *out_n = count;
        return 0;
    }
    int nb = median_cut_buckets(items, n, count, boxes);
    int pn = 0;
    for (int b = 0; b < nb && pn < count; b++) {
        rgba_t c = bucket_centroid_9bit(items, boxes[b].start, boxes[b].end);
        if (!rgb_in_list(out, pn, c))
            out[pn++] = c;
    }
    if (pn < count) {
        build_ranked_items(items, n, order);
        for (int i = 0; i < n && pn < count; i++) {
            rgba_t c = items[order[i]].rgb;
            if (!rgb_in_list(out, pn, c))
                out[pn++] = c;
        }
    }
    while (pn < count)
        out[pn++] = (rgba_t){.p = {0, 0, 0, 255}};
    *out_n = pn;
    return 0;
}

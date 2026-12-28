#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int zxn_build_nodither_palette(const zxn_image_t *img, int size, zxn_rgb_t *out, int *out_n)
{
    int count = size;
    mitem_t items[512];
    mbox_t boxes[512];
    int order[512];
    if (!out || !out_n) return -1;
    if (count < 2) count = 2;
    if (count > ZXN_MAX_PALETTE_COLORS) count = ZXN_MAX_PALETTE_COLORS;
    int n = build_items_9bit(img, items);
    if (n == 0) {
        for (int i = 0; i < count; i++) out[i] = (zxn_rgb_t){0, 0, 0};
        *out_n = count;
        return 0;
    }
    int nb = median_cut_buckets(items, n, count, boxes);
    int pn = 0;
    for (int b = 0; b < nb && pn < count; b++) {
        zxn_rgb_t c = bucket_centroid_9bit(items, boxes[b].start, boxes[b].end);
        if (!rgb_in_list(out, pn, c))
            out[pn++] = c;
    }
    if (pn < count) {
        build_ranked_items(items, n, order);
        for (int i = 0; i < n && pn < count; i++) {
            zxn_rgb_t c = items[order[i]].rgb;
            if (!rgb_in_list(out, pn, c))
                out[pn++] = c;
        }
    }
    while (pn < count)
        out[pn++] = (zxn_rgb_t){0, 0, 0};
    *out_n = pn;
    return 0;
}

#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int build_items_9bit(const zxn_image_t *img, mitem_t *items)
{
    uint32_t counts[512];
    int seen[512];
    int order[512];
    int n = 0;
    memset(counts, 0, sizeof(counts));
    memset(seen, 0, sizeof(seen));
    if (!img || !img->px || img->w <= 0 || img->h <= 0)
        return 0;
    size_t total = (size_t)img->w * (size_t)img->h;
    for (size_t i = 0; i < total; i++) {
        zxn_rgb_t c = img->px[i];
        uint16_t idx = (uint16_t)((zxn_q3(c.r) << 6) | (zxn_q3(c.g) << 3) | zxn_q3(c.b));
        counts[idx]++;
        if (!seen[idx]) {
            seen[idx] = 1;
            order[n++] = idx;
        }
    }
    for (int i = 0; i < n; i++) {
        items[i].rgb = idx9_rgb((uint16_t)order[i]);
        items[i].w = counts[order[i]];
        items[i].ord = i;
    }
    return n;
}

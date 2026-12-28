#include "retro_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int build_items_9bit(const rgb_t *img, mitem_t *items)
{
    uint32_t counts[512];
    int seen[512];
    int order[512];
    int n = 0;
    memset(counts, 0, sizeof(counts));
    memset(seen, 0, sizeof(seen));
    if (!img || !img->dat || img->x <= 0 || img->y <= 0)
        return 0;
    size_t total = (size_t)img->x * (size_t)img->y;
    for (size_t i = 0; i < total; i++) {
        rgba_t c = img->dat[0][i];
        uint16_t idx = (uint16_t)((PAL8TO3(c.p[R]) << 6) | (PAL8TO3(c.p[G]) << 3) | PAL8TO3(c.p[B]));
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

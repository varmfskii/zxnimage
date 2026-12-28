#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int zxn_build_corner_mediancut_palette(const zxn_image_t *img, int size, zxn_rgb_t *out, int *out_n)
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
    int minv[3] = {255, 255, 255}, maxv[3] = {0, 0, 0};
    for (int i = 0; i < n; i++) {
        int vals[3] = {items[i].rgb.r, items[i].rgb.g, items[i].rgb.b};
        for (int c = 0; c < 3; c++) {
            if (vals[c] < minv[c]) minv[c] = vals[c];
            if (vals[c] > maxv[c]) maxv[c] = vals[c];
        }
    }
    static const int corner_order[8][3] = {
        {0, 0, 0}, {1, 1, 1}, {1, 0, 0}, {0, 1, 0},
        {0, 0, 1}, {1, 1, 0}, {1, 0, 1}, {0, 1, 1}
    };
    int pn = 0;
    int max_corners = count < 8 ? count : 8;
    for (int ci = 0; ci < 8 && pn < max_corners; ci++) {
        zxn_rgb_t target;
        target.r = (uint8_t)(corner_order[ci][0] ? maxv[0] : minv[0]);
        target.g = (uint8_t)(corner_order[ci][1] ? maxv[1] : minv[1]);
        target.b = (uint8_t)(corner_order[ci][2] ? maxv[2] : minv[2]);
        int best = 0;
        long best_d = -1;
        for (int i = 0; i < n; i++) {
            long dr = (long)items[i].rgb.r - target.r;
            long dg = (long)items[i].rgb.g - target.g;
            long db = (long)items[i].rgb.b - target.b;
            long d = dr * dr + dg * dg + db * db;
            if (best_d < 0 || d < best_d) {
                best_d = d;
                best = i;
            }
        }
        zxn_rgb_t c = items[best].rgb;
        if (!rgb_in_list(out, pn, c))
            out[pn++] = c;
    }
    int remaining = count - pn;
    if (remaining > 0) {
        int nb = median_cut_buckets(items, n, remaining, boxes);
        for (int b = 0; b < nb && pn < count; b++) {
            zxn_rgb_t c = bucket_centroid_9bit(items, boxes[b].start, boxes[b].end);
            if (!rgb_in_list(out, pn, c))
                out[pn++] = c;
        }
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

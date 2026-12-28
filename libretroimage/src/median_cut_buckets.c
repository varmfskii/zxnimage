#include "retro_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int median_cut_buckets(mitem_t *items, int n_items, int target, mbox_t *boxes)
{
    int n_boxes = 1;
    mitem_t tmp[512];
    if (target <= 0 || n_items <= 0)
        return 0;
    if (target > 257) target = 257;
    boxes[0].start = 0;
    boxes[0].end = n_items;
    while (n_boxes < target) {
        int best_i = -1, best_span = -1, best_ch = 0;
        for (int b = 0; b < n_boxes; b++) {
            int s = boxes[b].start, e = boxes[b].end;
            if (e - s < 2)
                continue;
            uint8_t minv[3] = {255, 255, 255}, maxv[3] = {0, 0, 0};
            for (int k = s; k < e; k++) {
                uint8_t vals[3] = {items[k].rgb.p[R], items[k].rgb.p[G], items[k].rgb.p[B]};
                for (int c = 0; c < 3; c++) {
                    if (vals[c] < minv[c]) minv[c] = vals[c];
                    if (vals[c] > maxv[c]) maxv[c] = vals[c];
                }
            }
            int span = maxv[0] - minv[0];
            int ch = 0;
            if (maxv[1] - minv[1] > span) { span = maxv[1] - minv[1]; ch = 1; }
            if (maxv[2] - minv[2] > span) { span = maxv[2] - minv[2]; ch = 2; }
            if (span > best_span) {
                best_span = span;
                best_i = b;
                best_ch = ch;
            }
        }
        if (best_i < 0 || best_span <= 0)
            break;
        mbox_t box = boxes[best_i];
        /* pop box: shift later boxes left */
        for (int b = best_i; b < n_boxes - 1; b++)
            boxes[b] = boxes[b + 1];
        n_boxes--;

        int s = box.start, e = box.end;
        uint8_t minv[3] = {255, 255, 255}, maxv[3] = {0, 0, 0};
        for (int k = s; k < e; k++) {
            uint8_t vals[3] = {items[k].rgb.p[R], items[k].rgb.p[G], items[k].rgb.p[B]};
            for (int c = 0; c < 3; c++) {
                if (vals[c] < minv[c]) minv[c] = vals[c];
                if (vals[c] > maxv[c]) maxv[c] = vals[c];
            }
        }
        int r_span = maxv[0] - minv[0];
        int g_span = maxv[1] - minv[1];
        int b_span = maxv[2] - minv[2];
        int ch;
        if (r_span >= g_span && r_span >= b_span) ch = 0;
        else if (g_span >= r_span && g_span >= b_span) ch = 1;
        else ch = 2;
        (void)best_ch;
        sort_items_channel(items, s, e, ch, tmp);
        double total_w = 0.0;
        for (int k = s; k < e; k++)
            total_w += (double)items[k].w;
        double half_w = total_w / 2.0;
        double acc = 0.0;
        int split_at = 1;
        for (int k = s; k < e - 1; k++) {
            acc += (double)items[k].w;
            if (acc >= half_w) {
                split_at = k + 1 - s;
                break;
            }
        }
        boxes[n_boxes].start = s;
        boxes[n_boxes].end = s + split_at;
        n_boxes++;
        boxes[n_boxes].start = s + split_at;
        boxes[n_boxes].end = e;
        n_boxes++;
    }
    return n_boxes;
}

#include "retro_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void sort_items_channel(mitem_t *items, int start, int end, int ch, mitem_t *tmp)
{
    int n = end - start;
    if (n <= 1)
        return;
    int mid = n / 2;
    sort_items_channel(items, start, start + mid, ch, tmp);
    sort_items_channel(items, start + mid, end, ch, tmp);
    int i = start, j = start + mid, k = 0;
    while (i < start + mid && j < end) {
        uint8_t vi = ch == 0 ? items[i].rgb.p[R] : (ch == 1 ? items[i].rgb.p[G] : items[i].rgb.p[B]);
        uint8_t vj = ch == 0 ? items[j].rgb.p[R] : (ch == 1 ? items[j].rgb.p[G] : items[j].rgb.p[B]);
        if (vi <= vj)
            tmp[k++] = items[i++];
        else
            tmp[k++] = items[j++];
    }
    while (i < start + mid) tmp[k++] = items[i++];
    while (j < end) tmp[k++] = items[j++];
    for (int t = 0; t < n; t++)
        items[start + t] = tmp[t];
}

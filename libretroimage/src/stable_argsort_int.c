#include "retro_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void stable_argsort_int(const int *vals, int n, int *order)
{
    for (int i = 0; i < n; i++) order[i] = i;
    /* merge sort by vals */
    int tmp[ZXN_MAX_GRID];
    for (int width = 1; width < n; width *= 2) {
        for (int i = 0; i < n; i += 2 * width) {
            int l = i, m = i + width < n ? i + width : n, r = i + 2 * width < n ? i + 2 * width : n;
            int a = l, b = m, k = l;
            while (a < m && b < r) {
                if (vals[order[a]] <= vals[order[b]]) tmp[k++] = order[a++];
                else tmp[k++] = order[b++];
            }
            while (a < m) tmp[k++] = order[a++];
            while (b < r) tmp[k++] = order[b++];
        }
        memcpy(order, tmp, sizeof(int) * (size_t)n);
    }
}

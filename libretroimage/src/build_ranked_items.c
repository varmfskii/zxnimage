#include "retro_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int build_ranked_items(const mitem_t *items, int n, int *order)
{
    for (int i = 0; i < n; i++)
        order[i] = i;
    /* stable insertion sort descending by weight */
    for (int i = 1; i < n; i++) {
        int cur = order[i];
        int j = i;
        while (j > 0 && items[order[j - 1]].w < items[cur].w) {
            order[j] = order[j - 1];
            j--;
        }
        order[j] = cur;
    }
    return n;
}

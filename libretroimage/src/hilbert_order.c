#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int hilbert_order(int w, int h, pt_t **out)
{
    int side = 1;
    int maxwh = w > h ? w : h;
    if (w <= 0 || h <= 0 || (size_t)w > SIZE_MAX / (size_t)h / sizeof(pt_t))
        return -1;
    while (side < maxwh) {
        if (side > INT_MAX / 2)
            return -1;
        side *= 2;
    }
    pt_t *path = malloc((size_t)w * (size_t)h * sizeof(*path));
    if (!path) return -1;
    int n = 0;
    long long total = (long long)side * side;
    for (long long d = 0; d < total; d++) {
        int x = 0, y = 0;
        long long t = d;
        for (int s = 1; s < side; s *= 2) {
            int rx = (int)(1 & (t / 2));
            int ry = (int)(1 & (t ^ rx));
            if (ry == 0) {
                if (rx == 1) { x = s - 1 - x; y = s - 1 - y; }
                int tmp = x; x = y; y = tmp;
            }
            x += s * rx;
            y += s * ry;
            t /= 4;
        }
        if (x < w && y < h) {
            path[n].x = x;
            path[n].y = y;
            n++;
        }
    }
    *out = path;
    return 0;
}

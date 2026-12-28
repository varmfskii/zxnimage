#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

zxn_rgb_t bucket_centroid_9bit(const mitem_t *items, int s, int e)
{
    double w_sum = 0.0;
    double a[3] = {0.0, 0.0, 0.0};
    for (int k = s; k < e; k++) {
        w_sum += (double)items[k].w;
        a[0] += (double)items[k].rgb.r * (double)items[k].w;
        a[1] += (double)items[k].rgb.g * (double)items[k].w;
        a[2] += (double)items[k].rgb.b * (double)items[k].w;
    }
    if (w_sum <= 0.0)
        return items[s].rgb;
    zxn_rgb_t c;
    c.r = (uint8_t)rint(a[0] / w_sum);
    c.g = (uint8_t)rint(a[1] / w_sum);
    c.b = (uint8_t)rint(a[2] / w_sum);
    return zxn_quantize_9bit(c);
}

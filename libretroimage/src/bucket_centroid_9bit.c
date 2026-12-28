#include "retro_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

rgba_t bucket_centroid_9bit(const mitem_t *items, int s, int e)
{
    double w_sum = 0.0;
    double a[3] = {0.0, 0.0, 0.0};
    for (int k = s; k < e; k++) {
        w_sum += (double)items[k].w;
        a[0] += (double)items[k].rgb.p[R] * (double)items[k].w;
        a[1] += (double)items[k].rgb.p[G] * (double)items[k].w;
        a[2] += (double)items[k].rgb.p[B] * (double)items[k].w;
    }
    if (w_sum <= 0.0)
        return items[s].rgb;
    rgba_t c;
    c.p[R] = (uint8_t)rint(a[0] / w_sum);
    c.p[G] = (uint8_t)rint(a[1] / w_sum);
    c.p[B] = (uint8_t)rint(a[2] / w_sum);
    c.p[A] = 255;
    return retro_quantize_9bit(c);
}

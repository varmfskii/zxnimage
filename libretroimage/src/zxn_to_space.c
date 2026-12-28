#include "retro_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

void zxn_to_space(rgba_t c, retro_metric_t metric, double out[3])
{
    double lin[3];
    if (metric == RETRO_METRIC_RGB) {
        out[0] = (double)c.p[R] / 255.0;
        out[1] = (double)c.p[G] / 255.0;
        out[2] = (double)c.p[B] / 255.0;
        return;
    }
    lin[0] = zxn_linear_channel(c.p[R]);
    lin[1] = zxn_linear_channel(c.p[G]);
    lin[2] = zxn_linear_channel(c.p[B]);
    if (metric == RETRO_METRIC_LINEAR) {
        out[0] = lin[0];
        out[1] = lin[1];
        out[2] = lin[2];
        return;
    }
    {
        double l = cbrt(0.4122214708 * lin[0] + 0.5363325363 * lin[1] + 0.0514459929 * lin[2]);
        double m = cbrt(0.2119034982 * lin[0] + 0.6806995451 * lin[1] + 0.1073969566 * lin[2]);
        double s = cbrt(0.0883024619 * lin[0] + 0.2817188376 * lin[1] + 0.6299787005 * lin[2]);
        out[0] = 0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s;
        out[1] = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s;
        out[2] = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
    }
}

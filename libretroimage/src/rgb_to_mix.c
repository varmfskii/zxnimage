#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void rgb_to_mix(rgba_t c, int linear, double out[3])
{
    if (linear) {
        out[0] = zxn_linear_channel(c.p[R]);
        out[1] = zxn_linear_channel(c.p[G]);
        out[2] = zxn_linear_channel(c.p[B]);
    } else {
        out[0] = (double)c.p[R] / 255.0;
        out[1] = (double)c.p[G] / 255.0;
        out[2] = (double)c.p[B] / 255.0;
    }
}

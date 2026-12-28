#include "zxn_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void rgb_to_mix(zxn_rgb_t c, int linear, double out[3])
{
    if (linear) {
        out[0] = zxn_linear_channel(c.r);
        out[1] = zxn_linear_channel(c.g);
        out[2] = zxn_linear_channel(c.b);
    } else {
        out[0] = (double)c.r / 255.0;
        out[1] = (double)c.g / 255.0;
        out[2] = (double)c.b / 255.0;
    }
}

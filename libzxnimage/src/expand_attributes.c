#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

int expand_attributes(const uint8_t *attrs, int rows,
                                       int mode_8x1, uint8_t *out_192x32)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "expand_attributes(attrs=%p, rows=%d, mode_8x1=%d, out_192x32=%p)\n",
                (const void *)attrs,
                rows,
                mode_8x1,
                (const void *)out_192x32);
    if (!attrs || !out_192x32)
        return -1;
    if (mode_8x1) {
        if (rows != 192) return -1;
        memcpy(out_192x32, attrs, 192 * 32);
        return 0;
    }
    if (rows != 24) return -1;
    for (int y = 0; y < 192; y++)
        memcpy(out_192x32 + (size_t)y * 32, attrs + (size_t)(y / 8) * 32, 32);
    return 0;
}

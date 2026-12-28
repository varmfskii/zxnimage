#include "zxn_internal.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

zxn_image_t zxn_image_alloc(int w, int h)
{
    zxn_image_t img;
    img.w = w;
    img.h = h;
    img.px = NULL;
    if (w > 0 && h > 0 &&
        (size_t)w <= SIZE_MAX / (size_t)h / sizeof(*img.px)) {
        img.px = calloc((size_t)w * (size_t)h, sizeof(*img.px));
        if (img.px)
            return img;
    }
    img.w = img.h = 0;
    return img;
}

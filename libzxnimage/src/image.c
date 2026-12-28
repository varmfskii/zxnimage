#include "zxn_internal.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void zxn_image_free(zxn_image_t *img)
{
    if (!img)
        return;
    free(img->px);
    img->px = NULL;
    img->w = img->h = 0;
}

int read_int_token(FILE *fp, int *out)
{
    char tok[32];
    if (ppm_token(fp, tok, sizeof(tok)) != 0)
        return -1;
    return parse_int_token(tok, out);
}

uint8_t scale_channel(int value, int maxval)
{
    if (value < 0)
        value = 0;
    if (value > maxval)
        value = maxval;
    return (uint8_t)((value * 255 + maxval / 2) / maxval);
}

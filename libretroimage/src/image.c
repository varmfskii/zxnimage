#include "retro_internal.h"
#include <stdlib.h>
#include <string.h>

void image_free(rgb_t *img)
{
    if (get_verbose() > 1)
        fprintf(stderr, "image_free(img=%p)\n", (const void *)img);
    if (!img)
        return;
    free_rgb(*img);
    memset(img, 0, sizeof(*img));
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

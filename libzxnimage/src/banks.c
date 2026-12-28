#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void bank_hist_free(bank_hist_t *h)
{
    free(h->hp);
    h->hp = NULL;
}

void fit_size(int *bank, int len, int size, int fill)
{
    if (len > size) len = size;
    for (int i = len; i < size; i++)
        bank[i] = fill;
}

int find_int(const int *arr, int n, int v)
{
    for (int i = 0; i < n; i++)
        if (arr[i] == v)
            return 1;
    return 0;
}

int build_helper_9bit(const zxn_image_t *img, zxn_image_t *out)
{
    *out = zxn_image_alloc(img->w, img->h);
    if (!out->px) return -1;
    size_t n = (size_t)img->w * (size_t)img->h;
    for (size_t i = 0; i < n; i++)
        out->px[i] = zxn_quantize_9bit(img->px[i]);
    return 0;
}

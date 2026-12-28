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

int build_helper_9bit(const rgb_t *img, rgb_t *out)
{
    *out = zxn_image_alloc(img->x, img->y);
    if (!out->dat) return -1;
    size_t n = (size_t)img->x * (size_t)img->y;
    for (size_t i = 0; i < n; i++)
        out->dat[0][i] = zxn_quantize_9bit(img->dat[0][i]);
    return 0;
}

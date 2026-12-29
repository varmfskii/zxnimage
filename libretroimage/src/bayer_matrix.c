#include "retro_internal.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int bayer_matrix(int n, int *out)
{
    if (get_verbose() > 1)
        fprintf(stderr, "bayer_matrix(n=%d, out=%p)\n", n, (const void *)out);
    int *cur, *next;
    int size = 1;
    if (!out || n < 1 || (n & (n - 1)) != 0 || (long long)n * n > INT_MAX)
        return -1;
    cur = malloc(sizeof(int));
    if (!cur) return -1;
    cur[0] = 0;
    while (size < n) {
        next = malloc(sizeof(int) * (size_t)(size * 2) * (size_t)(size * 2));
        if (!next) { free(cur); return -1; }
        for (int r = 0; r < size; r++) {
            for (int c = 0; c < size; c++) {
                int v = cur[r * size + c];
                next[r * (2 * size) + c] = 4 * v;
                next[r * (2 * size) + c + size] = 4 * v + 2;
                next[(r + size) * (2 * size) + c] = 4 * v + 3;
                next[(r + size) * (2 * size) + c + size] = 4 * v + 1;
            }
        }
        free(cur);
        cur = next;
        size *= 2;
    }
    memcpy(out, cur, sizeof(int) * (size_t)(n * n));
    free(cur);
    return 0;
}

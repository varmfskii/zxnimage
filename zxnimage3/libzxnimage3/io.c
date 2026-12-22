#include "zxnimage3.h"
#include <stdio.h>
#include <stdlib.h>

int write_all(FILE *fp, const uint8_t *buf, size_t len) {
    if (!fp || (!buf && len > 0))
        return -1;
    if (len == 0)
        return 0;
    return (fwrite(buf, 1, len, fp) == len) ? 0 : -1;
}

int write_ordered_plane(FILE *fp, const uint8_t *src, size_t row_bytes,
                        int rows, int order) {
    if (!fp || !src || row_bytes == 0 || rows <= 0)
        return -1;

    size_t total = row_bytes * (size_t)rows;

    if (order == ORDER_LINEAR)
        return write_all(fp, src, total);

    uint8_t *perm = reorder_rows(src, row_bytes, rows, order);
    if (!perm)
        return -1;

    int ok = write_all(fp, perm, total);
    free(perm);
    return ok;
}

int write_ordered_cells(FILE *fp, const uint8_t *src, int cols, int rows,
                        int order) {
    if (!fp || !src || cols <= 0 || rows <= 0)
        return -1;

    size_t total = (size_t)cols * (size_t)rows;

    if (order == ORDER_LINEAR)
        return write_all(fp, src, total);

    uint8_t *perm = reorder_cells(src, cols, rows, order);
    if (!perm)
        return -1;

    int ok = write_all(fp, perm, total);
    free(perm);
    return ok;
}

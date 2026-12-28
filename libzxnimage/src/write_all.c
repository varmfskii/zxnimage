#include "conv_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int write_all(const char *path, const uint8_t *data, size_t len) {
    FILE *fp = path ? fopen(path, "wb") : stdout;
    if (!fp) {
        fprintf(stderr, "%s: cannot open output: %s\n", g_prog,
                path ? path : "(stdout)");
        return -1;
    }
    int rc = (len == 0 || fwrite(data, 1, len, fp) == len) ? 0 : -1;
    if (path) {
        if (fclose(fp) != 0)
            rc = -1;
    } else if (fflush(fp) != 0) {
        rc = -1;
    }
    if (rc != 0)
        fprintf(stderr, "%s: write failed: %s\n", g_prog,
                path ? path : "(stdout)");
    return rc;
}

#include "conv_internal.h"
#include <getopt.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int parse_simple_method(const char *arg, zxn_method_t *out) {
    if (strcmp(arg, "auto") == 0) *out = ZXN_METHOD_AUTO;
    else if (strcmp(arg, "kmeans") == 0) *out = ZXN_METHOD_KMEANS;
    else if (strcmp(arg, "cube") == 0) *out = ZXN_METHOD_CUBE;
    else {
        fprintf(stderr, "Unknown palette method '%s' (choose from auto, kmeans, cube)\n", arg);
        return -1;
    }
    return 0;
}

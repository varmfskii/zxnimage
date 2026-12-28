#include "conv_internal.h"
#include <getopt.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int parse_ulanext_method(const char *arg, zxn_method_t *out) {
    if (strcmp(arg, "legacy") == 0) *out = ZXN_METHOD_LEGACY;
    else if (strcmp(arg, "auto") == 0) *out = ZXN_METHOD_AUTO;
    else if (strcmp(arg, "pair") == 0) *out = ZXN_METHOD_PAIR;
    else if (strcmp(arg, "pixel") == 0) *out = ZXN_METHOD_PIXEL;
    else if (strcmp(arg, "independent") == 0) *out = ZXN_METHOD_INDEPENDENT;
    else if (strcmp(arg, "paper") == 0) *out = ZXN_METHOD_PAPER;
    else {
        fprintf(stderr, "Unknown ULANext method '%s'\n", arg);
        return -1;
    }
    return 0;
}

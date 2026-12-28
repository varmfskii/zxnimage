#include "zxn_internal.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *method_name(zxn_method_t m)
{
    switch (m) {
    case ZXN_METHOD_LEGACY: return "legacy";
    case ZXN_METHOD_KMEANS: return "kmeans";
    case ZXN_METHOD_CUBE: return "cube";
    case ZXN_METHOD_GRID: return "grid";
    case ZXN_METHOD_PAIR: return "pair";
    case ZXN_METHOD_PIXEL: return "pixel";
    case ZXN_METHOD_INDEPENDENT: return "independent";
    case ZXN_METHOD_PAPER: return "paper";
    default: return "auto";
    }
}

#include "conv_internal.h"
#include <getopt.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *conv_format_name(int fmt) {
    if (get_verbose() > 1)
        fprintf(stderr, "conv_format_name(fmt=%d)\n", fmt);
    switch (fmt) {
    case FMT_SCR: return "scr";
    case FMT_SHC: return "shc";
    case FMT_SHR: return "shr";
    case FMT_MLT: return "mlt";
    case FMT_MC: return "mc";
    case FMT_NXI: return "nxi";
    case FMT_SL2: return "sl2";
    case FMT_SLR: return "slr";
    case FMT_RAD: return "rad";
    default: return "?";
    }
}

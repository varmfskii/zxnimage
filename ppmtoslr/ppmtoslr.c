/*
 * ppmtoslr - convert a PPM image to a ZX Next .slr lo-resolution screen.
 *
 * Uses libzxnimage. Options are checked against this command's format and
 * direction; run "ppmtoslr --help" for the option list.
 */
#include "conv.h"

int main(int argc, char **argv)
{
    static const conv_cmd_t cmd = {
        "ppmtoslr", FMT_SLR, 0,
        CONV_OPT_ENCODE | CONV_OPT_PAL_APPEND,
        "convert a PPM image to a ZX Next .slr lo-resolution screen"
    };
    conv_cfg_t cfg;

    if (conv_parse_args(argc, argv, &cfg, &cmd) != 0)
        return 1;
    return conv_run(&cfg);
}

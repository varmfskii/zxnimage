/*
 * ppmtoshr - convert a PPM image to a ZX Spectrum .shr hi-resolution colour screen.
 *
 * Uses libzxnimage. Options are checked against this command's format and
 * direction; run "ppmtoshr --help" for the option list.
 */
#include "conv.h"

int main(int argc, char **argv)
{
    static const conv_cmd_t cmd = {
        "ppmtoshr", FMT_SHR, 0,
        CONV_OPT_ENCODE | CONV_OPT_ULA | CONV_OPT_DOUBLE,
        "convert a PPM image to a ZX Spectrum .shr hi-resolution colour screen"
    };
    conv_cfg_t cfg;

    if (conv_parse_args(argc, argv, &cfg, &cmd) != 0)
        return 1;
    return conv_run(&cfg);
}

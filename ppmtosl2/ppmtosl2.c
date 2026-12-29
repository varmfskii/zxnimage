/*
 * ppmtosl2 - convert a PPM image to a ZX Next .sl2 Layer 2 screen.
 *
 * Uses libzxnimage. Options are checked against this command's format and
 * direction; run "ppmtosl2 --help" for the option list.
 */
#include "conv.h"

int main(int argc, char **argv)
{
    static const conv_cmd_t cmd = {
        "ppmtosl2", FMT_SL2, 0,
        CONV_OPT_ENCODE | CONV_OPT_SL2_RES | CONV_OPT_PAL_APPEND |
        CONV_OPT_DOUBLE,
        "convert a PPM image to a ZX Next .sl2 Layer 2 screen"
    };
    conv_cfg_t cfg;

    if (conv_parse_args(argc, argv, &cfg, &cmd) != 0)
        return 1;
    return conv_run(&cfg);
}

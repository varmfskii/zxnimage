/*
 * ppmtomlt - convert a PPM image to a Timex .mlt 8x1 attribute screen.
 *
 * Uses libzxnimage. Options are checked against this command's format and
 * direction; run "ppmtomlt --help" for the option list.
 */
#include "conv.h"

int main(int argc, char **argv)
{
    static const conv_cmd_t cmd = {
        "ppmtomlt", FMT_MLT, 0,
        CONV_OPT_ENCODE | CONV_OPT_ULA,
        "convert a PPM image to a Timex .mlt 8x1 attribute screen"
    };
    conv_cfg_t cfg;

    if (conv_parse_args(argc, argv, &cfg, &cmd) != 0)
        return 1;
    return conv_run(&cfg);
}

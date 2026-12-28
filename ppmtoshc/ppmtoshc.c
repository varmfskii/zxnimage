/*
 * ppmtoshc - convert a PPM image to a Timex .shc hi-colour screen.
 *
 * Uses libzxnimage. Options are checked against this command's format and
 * direction; run "ppmtoshc --help" for the option list.
 */
#include "conv.h"

int main(int argc, char **argv)
{
    static const conv_cmd_t cmd = {
        "ppmtoshc", FMT_SHC, 0,
        CONV_OPT_ENCODE | CONV_OPT_ULA,
        "convert a PPM image to a Timex .shc hi-colour screen"
    };
    conv_cfg_t cfg;

    if (conv_parse_args(argc, argv, &cfg, &cmd) != 0)
        return 1;
    return conv_run(&cfg);
}

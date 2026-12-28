/*
 * ppmtorad - convert a PPM image to a ZX Next .rad Radastan screen.
 *
 * Uses libzxnimage. Options are checked against this command's format and
 * direction; run "ppmtorad --help" for the option list.
 */
#include "conv.h"

int main(int argc, char **argv)
{
    static const conv_cmd_t cmd = {
        "ppmtorad", FMT_RAD, 0,
        CONV_OPT_ENCODE | CONV_OPT_PAL_APPEND,
        "convert a PPM image to a ZX Next .rad Radastan screen"
    };
    conv_cfg_t cfg;

    if (conv_parse_args(argc, argv, &cfg, &cmd) != 0)
        return 1;
    return conv_run(&cfg);
}

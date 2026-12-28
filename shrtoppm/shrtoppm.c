/*
 * shrtoppm - convert a ZX Spectrum .shr hi-resolution colour screen to a PPM image.
 *
 * Uses libzxnimage. Options are checked against this command's format and
 * direction; run "shrtoppm --help" for the option list.
 */
#include "conv.h"

int main(int argc, char **argv)
{
    static const conv_cmd_t cmd = {
        "shrtoppm", FMT_SHR, 1,
        0,
        "convert a ZX Spectrum .shr hi-resolution colour screen to a PPM image"
    };
    conv_cfg_t cfg;

    if (conv_parse_args(argc, argv, &cfg, &cmd) != 0)
        return 1;
    return conv_run(&cfg);
}

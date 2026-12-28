/*
 * sl2toppm - convert a ZX Next .sl2 Layer 2 screen to a PPM image.
 *
 * Uses libzxnimage. Options are checked against this command's format and
 * direction; run "sl2toppm --help" for the option list.
 */
#include "conv.h"

int main(int argc, char **argv)
{
    static const conv_cmd_t cmd = {
        "sl2toppm", FMT_SL2, 1,
        CONV_OPT_SL2_RES,
        "convert a ZX Next .sl2 Layer 2 screen to a PPM image"
    };
    conv_cfg_t cfg;

    if (conv_parse_args(argc, argv, &cfg, &cmd) != 0)
        return 1;
    return conv_run(&cfg);
}

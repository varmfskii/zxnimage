/*
 * pptonxi - convert a PPM image to a .nxi Layer 2 image.
 *
 * Uses libzxnimage. Options are checked against this command's format and
 * direction; run "pptonxi --help" for the option list.
 */
#include "conv.h"

int main(int argc, char **argv)
{
    static const conv_cmd_t cmd = {
        "pptonxi", FMT_NXI, 0,
        CONV_OPT_ENCODE | CONV_OPT_NXI_PREFIX,
        "convert a PPM image to a .nxi Layer 2 image"
    };
    conv_cfg_t cfg;

    if (conv_parse_args(argc, argv, &cfg, &cmd) != 0)
        return 1;
    return conv_run(&cfg);
}

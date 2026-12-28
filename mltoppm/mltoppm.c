/*
 * mltoppm - convert a Timex .mlt 8x1 attribute screen to a PPM image.
 *
 * Uses libzxnimage. Options are checked against this command's format and
 * direction; run "mltoppm --help" for the option list.
 */
#include "conv.h"

int main(int argc, char **argv)
{
    static const conv_cmd_t cmd = {
        "mltoppm", FMT_MLT, 1,
        0,
        "convert a Timex .mlt 8x1 attribute screen to a PPM image"
    };
    conv_cfg_t cfg;

    if (conv_parse_args(argc, argv, &cfg, &cmd) != 0)
        return 1;
    return conv_run(&cfg);
}

#include "zxnconv.h"

#ifndef CMD_NAME
#error "CMD_NAME must be defined"
#endif
#ifndef CMD_FMT
#error "CMD_FMT must be defined"
#endif
#ifndef CMD_DECODE
#define CMD_DECODE 0
#endif

int main(int argc, char **argv) {
    conv_cfg_t cfg;
    if (parse_args_cmd(argc, argv, &cfg, CMD_NAME, CMD_FMT, CMD_DECODE) != 0)
        return 1;
    return zxnconv_run(&cfg);
}

#include "zxnconv.h"

int main(int argc, char **argv) {
    conv_cfg_t cfg;
    if (parse_args(argc, argv, &cfg) != 0)
        return 1;
    return zxnconv_run(&cfg);
}

#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

int apply_external_or_palette(const conv_cfg_t *cfg, const uint8_t *data,
                                     size_t len, int n_colors, zxn_rgb_t *pal,
                                     int *pal_n) {
    if (cfg->pal_in_path) {
        if (conv_load_external_palette(cfg->pal_in_path, pal, pal_n) != 0)
            return -1;
        return 0;
    }
    if (len == 0) {
        if (n_colors == 256)
            default_256_palette(pal);
        else if (n_colors == 16)
            default_256_palette(pal); /* first 16 entries are used */
        else
            return -1;
        *pal_n = n_colors;
        return 0;
    }
    return conv_decode_palette(data, len, n_colors, pal, pal_n);
}

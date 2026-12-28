#include "conv_internal.h"
#include <stdlib.h>
#include <string.h>

void save_preview(const conv_cfg_t *cfg, zxn_image_t *preview,
                         int *preview_live, int *rc) {
    if (*rc != 0 || !cfg->preview_path)
        return;
    if (!*preview_live) {
        *rc = -1;
        return;
    }
    *rc = zxn_image_save_ppm(cfg->preview_path, preview);
    zxn_image_free(preview);
    *preview_live = 0;
}

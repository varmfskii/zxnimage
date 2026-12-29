#include "zxn_internal.h"

const retro_version_t zxn_image_version = ZXN_VERSION_DATA;

const retro_version_t *zxn_version_info(void)
{
    if (get_verbose() > 1)
        fprintf(stderr, "zxn_version_info()\n");
    return &zxn_image_version;
}

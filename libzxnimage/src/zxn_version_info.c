#include "zxn_internal.h"

const retro_version_t zxn_image_version = ZXN_VERSION_DATA;

const retro_version_t *zxn_version_info(void)
{
    return &zxn_image_version;
}

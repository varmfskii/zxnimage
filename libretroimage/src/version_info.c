#include "retro_internal.h"

const retro_version_t retro_image_version = RETRO_VERSION_DATA;

const retro_version_t *version_info(void)
{
    return &retro_image_version;
}

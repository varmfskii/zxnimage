#include "retro_internal.h"

const retro_version_t retro_image_version = RETRO_VERSION_DATA;

const retro_version_t *retro_version_info(void)
{
    if (get_verbose() > 1)
        fprintf(stderr, "retro_version_info()\n");
    return &retro_image_version;
}

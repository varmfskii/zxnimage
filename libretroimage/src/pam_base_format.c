#include "retro_internal.h"
#include "legacy_pam.h"

int pam_base_format(int format)
{
    if (format == PBM_FORMAT || format == RPBM_FORMAT)
        return 0;
    if (format == PGM_FORMAT || format == RPGM_FORMAT)
        return 1;
    if (format == PPM_FORMAT || format == RPPM_FORMAT)
        return 2;
    if (format == PAM_FORMAT)
        return 3;
    return -1;
}

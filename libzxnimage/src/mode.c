#include "zxn_internal.h"
#include <string.h>

int zxn_mode_8x1(const char *mode)
{
    if (!mode)
        return 0;
    return strcmp(mode, "shc") == 0 || strcmp(mode, "mlt") == 0 || strcmp(mode, "mc") == 0;
}

int zxn_mode_valid(const char *mode)
{
    if (!mode)
        return 0;
    return strcmp(mode, "scr") == 0 || strcmp(mode, "shc") == 0 ||
           strcmp(mode, "mlt") == 0 || strcmp(mode, "mc") == 0;
}

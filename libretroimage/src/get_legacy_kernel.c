#include "retro_internal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int get_legacy_kernel(const char *canon, const tap_t **taps, int *ntaps)
{
    static const tap_t fs[] = {
        {1, 0, 7.0 / 16.0}, {-1, 1, 3.0 / 16.0},
        {0, 1, 5.0 / 16.0}, {1, 1, 1.0 / 16.0}
    };
    static const tap_t atk[] = {
        {1, 0, 1.0 / 8.0}, {2, 0, 1.0 / 8.0},
        {-1, 1, 1.0 / 8.0}, {0, 1, 1.0 / 8.0},
        {1, 1, 1.0 / 8.0}, {0, 2, 1.0 / 8.0}
    };
    if (strcmp(canon, "floyd-steinberg") == 0) {
        *taps = fs; *ntaps = 4; return 0;
    }
    if (strcmp(canon, "atkinson") == 0) {
        *taps = atk; *ntaps = 6; return 0;
    }
    return -1;
}

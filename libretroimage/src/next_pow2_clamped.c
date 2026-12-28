#include "retro_internal.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

int next_pow2_clamped(int value, int min_val, int max_val)
{
    int p = 1;
    if (value <= min_val)
        return min_val;
    while (p < value)
        p <<= 1;
    if (p < min_val) p = min_val;
    if (p > max_val) p = max_val;
    return p;
}

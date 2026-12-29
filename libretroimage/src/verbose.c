#include "retro_internal.h"

#ifdef DEBUG
static int verbose_level = 1;
#else
static int verbose_level = 0;
#endif

int get_verbose(void)
{
    return verbose_level;
}

void set_verbose(int v)
{
    verbose_level = v;
}

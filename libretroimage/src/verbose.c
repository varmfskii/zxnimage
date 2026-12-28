#include "retro_internal.h"

static int legacy_verbose = 0;

int get_verbose(void)
{
    return legacy_verbose;
}

void set_verbose(int v)
{
    legacy_verbose = v;
}

#include "zxn_internal.h"

static int legacy_verbose = 0;

int get_verbose(void)
{
    return legacy_verbose;
}

int libzxntoolsver(int print)
{
    if (print)
        fprintf(stderr, "ZX Next Tools version %d.%02d.%02d %s\n",
                ZXNV >> 16, (ZXNV >> 8) & 0xff, ZXNV & 0xff, ZXND);
    return ZXNV;
}

void set_verbose(int v)
{
    legacy_verbose = v;
}

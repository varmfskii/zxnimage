#include "zxn_internal.h"

int libzxntoolsver(int print)
{
    if (get_verbose() > 1)
        fprintf(stderr, "libzxntoolsver(print=%d)\n", print);
    if (print)
        fprintf(stderr, "ZX Next Tools version %d.%02d.%02d %s\n",
                ZXNV >> 16, (ZXNV >> 8) & 0xff, ZXNV & 0xff, ZXND);
    return ZXNV;
}

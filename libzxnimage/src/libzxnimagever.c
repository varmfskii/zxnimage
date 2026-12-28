#include "../zxnimage.h"
#include <stdio.h>

int libzxnimagever(int print)
{
    const retro_version_t *v = zxn_version_info();
    if (print)
        fprintf(stderr, "%s version %s %s\n", v->name, v->string, v->date);
    return (int)v->code;
}

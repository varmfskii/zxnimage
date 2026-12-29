#include "retroimage.h"
#include <stdio.h>

int libretroimagever(int print)
{
    if (get_verbose() > 1)
        fprintf(stderr, "libretroimagever(print=%d)\n", print);
    const retro_version_t *v = retro_version_info();
    if (print)
        fprintf(stderr, "%s version %s %s\n", v->name, v->string, v->date);
    return (int)v->code;
}

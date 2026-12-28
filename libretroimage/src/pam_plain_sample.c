#include "retro_internal.h"
#include <errno.h>
#include <stdlib.h>

int pam_plain_sample(FILE *fp, uint32_t *out)
{
    char tok[32];
    char *end;
    unsigned long v;
    if (ppm_token(fp, tok, sizeof(tok)) != 0)
        return -1;
    errno = 0;
    v = strtoul(tok, &end, 10);
    if (end == tok || *end != '\0' || errno == ERANGE || v > 0xffffUL)
        return -1;
    *out = (uint32_t)v;
    return 0;
}

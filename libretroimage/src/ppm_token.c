#include "retro_internal.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int ppm_token(FILE *fp, char *buf, size_t cap)
{
    int c;
    size_t n = 0;
    for (;;) {
        c = fgetc(fp);
        if (c == EOF)
            return -1;
        if (c == '#') {
            while ((c = fgetc(fp)) != EOF && c != '\n')
                ;
            continue;
        }
        if (!isspace(c))
            break;
    }
    for (;;) {
        if (isspace(c)) {
            ungetc(c, fp);
            break;
        }
        if (c == '#') {
            while ((c = fgetc(fp)) != EOF && c != '\n')
                ;
            if (c == '\n')
                ungetc(c, fp);
            break;
        }
        if (n + 1 >= cap)
            return -1;
        buf[n++] = (char)c;
        c = fgetc(fp);
        if (c == EOF)
            break;
    }
    buf[n] = '\0';
    return n ? 0 : -1;
}

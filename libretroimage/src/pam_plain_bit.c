#include "retro_internal.h"

int pam_plain_bit(FILE *fp, uint32_t *out)
{
    int c;
    for (;;) {
        c = fgetc(fp);
        if (c == EOF)
            return -1;
        if (c == '#') {
            while ((c = fgetc(fp)) != EOF && c != '\n')
                ;
            if (c == EOF)
                return -1;
            continue;
        }
        if (c == '0' || c == '1')
            break;
    }
    *out = (c == '1') ? 0u : 1u;
    return 0;
}

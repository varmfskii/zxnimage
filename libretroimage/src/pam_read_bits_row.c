#include "retro_internal.h"

int pam_read_bits_row(FILE *fp, uint32_t *row, int width)
{
    int c = 0;
    int x;
    for (x = 0; x < width; x++) {
        if ((x & 7) == 0) {
            c = fgetc(fp);
            if (c == EOF)
                return -1;
        }
        row[x] = (c & (0x80 >> (x & 7))) ? 0u : 1u;
    }
    return 0;
}

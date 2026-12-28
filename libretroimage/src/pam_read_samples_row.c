#include "retro_internal.h"

int pam_read_samples_row(FILE *fp, uint32_t *row, int xsize, int depth, int bps)
{
    int x, d;
    for (x = 0; x < xsize; x++) {
        for (d = 0; d < depth; d++) {
            uint32_t v;
            if (bps == 1) {
                int c = fgetc(fp);
                if (c == EOF)
                    return -1;
                v = (uint32_t)c;
            } else {
                int hi = fgetc(fp);
                int lo = fgetc(fp);
                if (hi == EOF || lo == EOF)
                    return -1;
                v = ((uint32_t)hi << 8) | (uint32_t)lo;
            }
            row[x * depth + d] = v;
        }
    }
    return 0;
}

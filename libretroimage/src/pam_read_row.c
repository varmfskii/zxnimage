#include "retro_internal.h"
#include "legacy_pam.h"

int pam_read_row(const struct pam *inpam, uint32_t *row, int xsize, int depth)
{
    int base, plain, x, d, bps;
    FILE *fp;
    if (!inpam || !inpam->file || xsize <= 0 || depth <= 0)
        return -1;
    base = pam_base_format(inpam->format);
    if (base < 0)
        return -1;
    plain = inpam->plainformat != 0;
    fp = inpam->file;
    if (base == 0) {
        if (plain) {
            for (x = 0; x < xsize; x++)
                if (pam_plain_bit(fp, &row[x]) != 0)
                    return -1;
            return 0;
        }
        return pam_read_bits_row(fp, row, xsize);
    }
    if (plain) {
        for (x = 0; x < xsize; x++)
            for (d = 0; d < depth; d++)
                if (pam_plain_sample(fp, &row[x * depth + d]) != 0)
                    return -1;
        return 0;
    }
    bps = inpam->bytes_per_sample ? (int)inpam->bytes_per_sample :
          (inpam->maxval > 255 ? 2 : 1);
    return pam_read_samples_row(fp, row, xsize, depth, bps);
}

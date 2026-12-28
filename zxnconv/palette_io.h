#ifndef PPMTOSCR_PALETTE_IO_H
#define PPMTOSCR_PALETTE_IO_H

#include "../libzxnimage/zxnimage.h"

/* Load an external palette file into out (at most max colors).
 * Supports text RGB lines, raw 8-bit, raw 9-bit and raw RGBA (.pal) files.
 * Returns 0 on success and sets *out_n, or -1 on error. */
int pal_load_file(const char *path, zxn_rgb_t *out, int max, int *out_n);

#endif /* PPMTOSCR_PALETTE_IO_H */

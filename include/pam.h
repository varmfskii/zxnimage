/*
 * Minimal PAM/PBM/PGM/PPM compatibility definitions for zxnimage.
 *
 * This replaces the old bundled netpbm headers. The struct pam layout matches
 * the legacy libzxntools API, so existing callers that fill a struct pam can
 * still pass it to readbm(), readrgb() and readixed().
 */
#ifndef PAM_H
#define PAM_H

#include <stdio.h>

typedef unsigned long sample;

struct pam {
    unsigned int size;
    unsigned int len;
    FILE *file;
    int format;
    unsigned int plainformat;
    int height;
    int width;
    unsigned int depth;
    sample maxval;
    unsigned int bytes_per_sample;
    char tuple_type[256];
    unsigned int allocation_depth;
};

#define PBM_FORMAT ('P' * 256 + '1')
#define RPBM_FORMAT ('P' * 256 + '4')
#define PGM_FORMAT ('P' * 256 + '2')
#define RPGM_FORMAT ('P' * 256 + '5')
#define PPM_FORMAT ('P' * 256 + '3')
#define RPPM_FORMAT ('P' * 256 + '6')
#define PAM_FORMAT ('P' * 256 + '7')

#define PAM_PBM_TUPLETYPE "BLACKANDWHITE"
#define PAM_PGM_TUPLETYPE "GRAYSCALE"
#define PAM_PPM_TUPLETYPE "RGB"

#define PAM_BLACK 0
#define PAM_BW_WHITE 1

#endif /* PAM_H */

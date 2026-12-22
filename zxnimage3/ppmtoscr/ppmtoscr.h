#ifndef PPMTOSCR_H
#define PPMTOSCR_H

#include "../libzxnimage3/zxnimage3.h"
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifndef PPMV
#define PPMV 0x030000u
#endif

#ifndef PPMD
#define PPMD "20261221"
#endif

typedef struct {
    char *img_in_path;
    char *img_out_path;
    char *pal_in_path;
    char *pal_out_path;

    uint32_t ink_colors : 9;
    uint32_t pap_colors : 9;
    uint32_t ulanext : 1;
    uint32_t ulaplus : 1;
    uint32_t x9bit : 1;
    uint32_t perceptual : 1;

    uint32_t dither : 5;
    uint32_t bayer_size : 5;
    unsigned err_clamp;

    uint8_t verbose;
} ppmtoscr_cfg_t;

/* cli.c */
int parse_args(int argc, char **argv, ppmtoscr_cfg_t *cfg);
void print_usage(FILE *fp);

/* process.c */
pal_t scr_palette(rgb_t img, ulactx_t ula);
uint8_t *scr_solve_attrs(rgb_t img, pal_t pal, ulactx_t ula);
uint8_t *scr_dither(rgb_t img, const uint8_t *attrs, pal_t pal, ulactx_t ula);
int scr_pack(const uint8_t *bits, int w, int h, pal_t pal, uint8_t **scr_out,
	     size_t *scr_len, uint8_t **pal_out, size_t *pal_len);

/* ppmtoscr.c */
int write_scr_output(FILE *fp, rgb_t img, pal_t pal, const uint8_t *attrs,
		     const uint8_t *bits, ulactx_t ula, ppmtoscr_cfg_t cfg);
int write_pal_file(const char *path, pal_t pal);

#endif /* PPMTOSCR_H */

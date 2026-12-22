#include "ppmtoscr.h"
#include <stdio.h>
#include <stdlib.h>

static void free_pipeline(pal_t *pal, uint8_t *attrs, uint8_t *bits) {
    free(bits);
    free(attrs);
    free(pal->dat);
    pal->dat = NULL;
    pal->l = 0;
}

static int write_pal_to_path(const char *path, pal_t pal) {
    size_t pal_len = 0;
    uint8_t *pal_buf = pack_pal(pal, &pal_len);
    if (!pal_buf)
        return -1;

    FILE *fp = fopen(path, "wb");
    if (!fp) {
        free(pal_buf);
        return -1;
    }

    int rc = write_all(fp, pal_buf, pal_len);
    if (fclose(fp) != 0)
        rc = -1;

    free(pal_buf);
    return rc;
}

int write_pal_file(const char *path, pal_t pal) {
    if (!path)
        return -1;
    return write_pal_to_path(path, pal);
}

int write_scr_output(FILE *fp, rgb_t img, pal_t pal,
                     const uint8_t *attrs, const uint8_t *bits,
                     ulactx_t ula, ppmtoscr_cfg_t cfg) {
    if (!fp || !img.px || !pal.dat || !attrs || !bits)
        return -1;

    int cols = img.w / 8;
    int rows = img.h / 8;
    int bpr = img.w / 8;

    size_t bm_len = 0;
    uint8_t *bm_buf = pack_ula(bits, img.w, img.h, &bm_len);
    if (!bm_buf)
        return -1;

    if (write_ordered_plane(fp, bm_buf, (size_t)bpr, img.h, ORDER_SPECTRUM) != 0) {
        free(bm_buf);
        return -1;
    }
    free(bm_buf);

    size_t attr_len = 0;
    uint8_t *attr_buf = pack_attr(attrs, cols, rows, ula, &attr_len);
    if (!attr_buf)
        return -1;

    int rc = write_ordered_cells(fp, attr_buf, cols, rows, ORDER_LINEAR);
    free(attr_buf);
    if (rc != 0)
        return -1;

    if (cfg.pal_out_path) {
        size_t pal_len = 0;
        uint8_t *pal_buf = pack_pal(pal, &pal_len);
        if (!pal_buf)
            return -1;
        rc = write_all(fp, pal_buf, pal_len);
        free(pal_buf);
        if (rc != 0)
            return -1;
    }

    return 0;
}

int main(int argc, char **argv) {
    ppmtoscr_cfg_t cfg = {0};
    parse_args(argc, argv, &cfg);

    rgb_t img = {0};
    if (load_ppm(cfg.img_in_path, &img) != 0) {
        fprintf(stderr, "ppmtoscr: failed to load PPM: %s\n", cfg.img_in_path);
        return 1;
    }

    ulactx_t ula = {
        .ink_colors = cfg.ink_colors,
        .pap_colors = cfg.pap_colors,
        .ulanext    = cfg.ulanext,
        .ulaplus    = cfg.ulaplus,
        .x9bit      = cfg.x9bit,
    };

    pal_t pal = scr_palette(img, ula);
    if (!pal.dat || pal.l == 0) {
        fprintf(stderr, "ppmtoscr: palette construction failed\n");
        free_ppm(&img);
        return 1;
    }

    uint8_t *attrs = scr_solve_attrs(img, pal, ula);
    if (!attrs) {
        fprintf(stderr, "ppmtoscr: attribute solve failed\n");
        free_pipeline(&pal, NULL, NULL);
        free_ppm(&img);
        return 1;
    }

    uint8_t *bits = scr_dither(img, attrs, pal, ula);
    if (!bits) {
        fprintf(stderr, "ppmtoscr: dither failed\n");
        free_pipeline(&pal, attrs, NULL);
        free_ppm(&img);
        return 1;
    }

    const char *out_path = cfg.img_out_path;
    FILE *out_fp = fopen(out_path, "wb");
    if (!out_fp) {
        fprintf(stderr, "ppmtoscr: failed to open output: %s\n", out_path);
        free_pipeline(&pal, attrs, bits);
        free_ppm(&img);
        return 1;
    }

    int write_rc = write_scr_output(out_fp, img, pal, attrs, bits, ula, cfg);
    if (fclose(out_fp) != 0)
        write_rc = -1;

    if (write_rc != 0) {
        fprintf(stderr, "ppmtoscr: failed writing output: %s\n", out_path);
        free_pipeline(&pal, attrs, bits);
        free_ppm(&img);
        return 1;
    }

    const char *pal_path = cfg.pal_out_path;
    if (pal_path) {
        if (write_pal_to_path(pal_path, pal) != 0) {
            fprintf(stderr, "ppmtoscr: failed writing palette: %s\n", pal_path);
            free_pipeline(&pal, attrs, bits);
            free_ppm(&img);
            return 1;
        }
    }

    free_pipeline(&pal, attrs, bits);
    free_ppm(&img);
    return 0;
}

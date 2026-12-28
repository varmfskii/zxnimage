#include "conv_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *g_prog = "converter";

int write_palette(const char *path, const zxn_rgb_t *pal, int pal_n,
                         int bits) {
    if (!path)
        return 0;
    uint8_t buf[ZXN_MAX_PALETTE_COLORS * 2];
    size_t len = 0;
    if (zxn_encode_palette_bytes(pal, pal_n, bits, buf, &len) != 0)
        return -1;
    return write_all(path, buf, len);
}

int conv_run(conv_cfg_t *cfg_in) {
    conv_cfg_t cfg = *cfg_in;
    g_prog = cfg.prog ? cfg.prog : "converter";

    if (cfg.verbose)
        fprintf(stderr, "%s: %s %s -> %s\n", g_prog,
                cfg.decode ? "decode" : "encode", conv_format_name(cfg.fmt),
                cfg.img_out_path ? cfg.img_out_path : "(stdout)");

    if (cfg.decode) {
        uint8_t *data = NULL;
        size_t len = 0;
        if (read_all(cfg.img_in_path, &data, &len) != 0)
            return 1;
        zxn_image_t img;
        zxn_rgb_t pal[ZXN_MAX_PALETTE_COLORS];
        int pal_n = 0;
        int rc = conv_decode(data, len, &cfg, &img, pal, &pal_n);
        free(data);
        if (rc != 0) {
            fprintf(stderr, "%s: decode failed: %s\n", g_prog, cfg.img_in_path);
            return 1;
        }
        rc = write_ppm(cfg.img_out_path, &img);
        zxn_image_free(&img);
        if (rc == 0 && cfg.pal_out_path)
            rc = write_palette(cfg.pal_out_path, pal, pal_n,
                               cfg.x9bit ? 9 : 8);
        if (rc != 0)
            return 1;
        if (cfg.verbose)
            fprintf(stderr, "%s: palette entries: %d\n", g_prog, pal_n);
        return 0;
    }

    zxn_image_t img;
    if (zxn_image_load_ppm(cfg.img_in_path, &img) != 0) {
        fprintf(stderr, "%s: failed to load PPM: %s\n", g_prog, cfg.img_in_path);
        return 1;
    }
    uint8_t *out = NULL;
    size_t out_len = 0;
    zxn_rgb_t pal[ZXN_MAX_PALETTE_COLORS];
    int pal_n = 0;
    int rc = conv_encode(&img, &cfg, &out, &out_len, pal, &pal_n);
    zxn_image_free(&img);
    if (rc != 0) {
        fprintf(stderr, "%s: encode failed\n", g_prog);
        return 1;
    }
    rc = write_all(cfg.img_out_path, out, out_len);
    free(out);
    if (rc == 0 && cfg.pal_out_path)
        rc = write_palette(cfg.pal_out_path, pal, pal_n,
                           cfg.x9bit ? 9 : 8);
    if (rc != 0)
        return 1;
    if (cfg.verbose)
        fprintf(stderr, "%s: wrote %zu bytes\n", g_prog, out_len);
    return 0;
}

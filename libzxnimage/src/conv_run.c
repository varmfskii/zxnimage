#include "conv.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *g_prog = "converter";

static int read_all(const char *path, uint8_t **out, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        fprintf(stderr, "%s: cannot open input: %s\n", g_prog, path);
        return -1;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return -1;
    }
    long sz = ftell(fp);
    if (sz < 0) {
        fclose(fp);
        return -1;
    }
    rewind(fp);
    uint8_t *buf = malloc(sz > 0 ? (size_t)sz : 1);
    if (!buf) {
        fclose(fp);
        return -1;
    }
    size_t n = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    if (n != (size_t)sz) {
        free(buf);
        return -1;
    }
    *out = buf;
    *out_len = n;
    return 0;
}

static int write_all(const char *path, const uint8_t *data, size_t len) {
    FILE *fp = path ? fopen(path, "wb") : stdout;
    if (!fp) {
        fprintf(stderr, "%s: cannot open output: %s\n", g_prog,
                path ? path : "(stdout)");
        return -1;
    }
    int rc = (len == 0 || fwrite(data, 1, len, fp) == len) ? 0 : -1;
    if (path) {
        if (fclose(fp) != 0)
            rc = -1;
    } else if (fflush(fp) != 0) {
        rc = -1;
    }
    if (rc != 0)
        fprintf(stderr, "%s: write failed: %s\n", g_prog,
                path ? path : "(stdout)");
    return rc;
}

static int write_ppm(const char *path, const zxn_image_t *img) {
    FILE *fp = path ? fopen(path, "wb") : stdout;
    if (!fp) {
        fprintf(stderr, "%s: cannot open output: %s\n", g_prog,
                path ? path : "(stdout)");
        return -1;
    }
    if (fprintf(fp, "P6\n%d %d\n255\n", img->w, img->h) < 0) {
        if (path)
            fclose(fp);
        return -1;
    }
    size_t n = (size_t)img->w * (size_t)img->h;
    int rc = 0;
    for (size_t i = 0; i < n; i++) {
        uint8_t rgb[3] = {img->px[i].r, img->px[i].g, img->px[i].b};
        if (fwrite(rgb, 1, 3, fp) != 3) {
            rc = -1;
            break;
        }
    }
    if (path) {
        if (fclose(fp) != 0)
            rc = -1;
    } else if (fflush(fp) != 0) {
        rc = -1;
    }
    if (rc != 0)
        fprintf(stderr, "%s: write failed: %s\n", g_prog,
                path ? path : "(stdout)");
    return rc;
}

static int write_palette(const char *path, const zxn_rgb_t *pal, int pal_n,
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


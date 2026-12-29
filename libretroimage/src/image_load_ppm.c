#include "retro_internal.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int image_load_ppm(const char *path, rgb_t *out)
{
    if (get_verbose() > 1)
        fprintf(stderr,
                "image_load_ppm(path=%s, out=%p)\n",
                path ? path : "(null)",
                (const void *)out);
    FILE *fp;
    char tok[32];
    int w, h, maxval, kind;
    rgb_t img;
    size_t total;
    if (!path || !out)
        return -1;
    fp = fopen(path, "rb");
    if (!fp)
        return -1;
    if (ppm_token(fp, tok, sizeof(tok)) != 0 || tok[0] != 'P' ||
        (tok[1] != '3' && tok[1] != '6') || tok[2] != '\0') {
        fclose(fp);
        return -1;
    }
    kind = tok[1] - '0';
    if (read_int_token(fp, &w) != 0 || read_int_token(fp, &h) != 0 ||
        read_int_token(fp, &maxval) != 0 ||
        w <= 0 || h <= 0 || maxval <= 0 || maxval > 65535) {
        fclose(fp);
        return -1;
    }
    total = (size_t)w * (size_t)h;
    if ((size_t)w != total / (size_t)h) {
        fclose(fp);
        return -1;
    }
    img = image_alloc(w, h);
    if (!img.dat) {
        fclose(fp);
        return -1;
    }
    if (kind == 6) {
        /* Skip exactly one whitespace byte after maxval (and the LF of CRLF). */
        int c = fgetc(fp);
        if (c == '\r') {
            int c2 = fgetc(fp);
            if (c2 != '\n' && c2 != EOF)
                ungetc(c2, fp);
        } else if (c == EOF || !isspace(c)) {
            fclose(fp);
            image_free(&img);
            return -1;
        }
    }
    for (size_t i = 0; i < total; i++) {
        int r, g, b;
        if (kind == 6) {
            int hi, lo;
            if (maxval > 255) {
                hi = fgetc(fp); lo = fgetc(fp);
                if (hi == EOF || lo == EOF) goto fail;
                r = (hi << 8) | lo;
                hi = fgetc(fp); lo = fgetc(fp);
                if (hi == EOF || lo == EOF) goto fail;
                g = (hi << 8) | lo;
                hi = fgetc(fp); lo = fgetc(fp);
                if (hi == EOF || lo == EOF) goto fail;
                b = (hi << 8) | lo;
            } else {
                r = fgetc(fp);
                g = fgetc(fp);
                b = fgetc(fp);
                if (r == EOF || g == EOF || b == EOF) goto fail;
            }
        } else {
            if (read_int_token(fp, &r) != 0 || read_int_token(fp, &g) != 0 ||
                read_int_token(fp, &b) != 0)
                goto fail;
        }
        img.dat[0][i].p[R] = scale_channel(r, maxval);
        img.dat[0][i].p[G] = scale_channel(g, maxval);
        img.dat[0][i].p[B] = scale_channel(b, maxval);
        img.dat[0][i].p[A] = 255;
    }
    fclose(fp);
    *out = img;
    return 0;

fail:
    fclose(fp);
    image_free(&img);
    return -1;
}

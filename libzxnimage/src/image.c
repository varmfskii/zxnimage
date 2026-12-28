#include "zxn_internal.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

zxn_image_t zxn_image_alloc(int w, int h)
{
    zxn_image_t img;
    img.w = w;
    img.h = h;
    img.px = NULL;
    if (w > 0 && h > 0 &&
        (size_t)w <= SIZE_MAX / (size_t)h / sizeof(*img.px)) {
        img.px = calloc((size_t)w * (size_t)h, sizeof(*img.px));
        if (img.px)
            return img;
    }
    img.w = img.h = 0;
    return img;
}

void zxn_image_free(zxn_image_t *img)
{
    if (!img)
        return;
    free(img->px);
    img->px = NULL;
    img->w = img->h = 0;
}

/* Read one PPM token. The delimiter stays in the stream so binary data can
 * follow the maxval token directly. */
static int ppm_token(FILE *fp, char *buf, size_t cap)
{
    int c;
    size_t n = 0;
    for (;;) {
        c = fgetc(fp);
        if (c == EOF)
            return -1;
        if (c == '#') {
            while ((c = fgetc(fp)) != EOF && c != '\n')
                ;
            continue;
        }
        if (!isspace(c))
            break;
    }
    for (;;) {
        if (isspace(c)) {
            ungetc(c, fp);
            break;
        }
        if (c == '#') {
            while ((c = fgetc(fp)) != EOF && c != '\n')
                ;
            if (c == '\n')
                ungetc(c, fp);
            break;
        }
        if (n + 1 >= cap)
            return -1;
        buf[n++] = (char)c;
        c = fgetc(fp);
        if (c == EOF)
            break;
    }
    buf[n] = '\0';
    return n ? 0 : -1;
}

static int parse_int_token(const char *tok, int *out)
{
    char *end;
    long v;
    errno = 0;
    v = strtol(tok, &end, 10);
    if (end == tok || *end != '\0' || errno == ERANGE || v < INT_MIN || v > INT_MAX)
        return -1;
    *out = (int)v;
    return 0;
}

static int read_int_token(FILE *fp, int *out)
{
    char tok[32];
    if (ppm_token(fp, tok, sizeof(tok)) != 0)
        return -1;
    return parse_int_token(tok, out);
}

static uint8_t scale_channel(int value, int maxval)
{
    if (value < 0)
        value = 0;
    if (value > maxval)
        value = maxval;
    return (uint8_t)((value * 255 + maxval / 2) / maxval);
}

int zxn_image_load_ppm(const char *path, zxn_image_t *out)
{
    FILE *fp;
    char tok[32];
    int w, h, maxval, kind;
    zxn_image_t img;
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
    img = zxn_image_alloc(w, h);
    if (!img.px) {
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
            zxn_image_free(&img);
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
        img.px[i].r = scale_channel(r, maxval);
        img.px[i].g = scale_channel(g, maxval);
        img.px[i].b = scale_channel(b, maxval);
    }
    fclose(fp);
    *out = img;
    return 0;

fail:
    fclose(fp);
    zxn_image_free(&img);
    return -1;
}

int zxn_image_save_ppm(const char *path, const zxn_image_t *img)
{
    FILE *fp;
    size_t total;
    if (!path || !img || !img->px || img->w <= 0 || img->h <= 0)
        return -1;
    total = (size_t)img->w * (size_t)img->h;
    if ((size_t)img->w != total / (size_t)img->h)
        return -1;
    fp = fopen(path, "wb");
    if (!fp)
        return -1;
    if (fprintf(fp, "P6\n%d %d\n255\n", img->w, img->h) < 0) {
        fclose(fp);
        return -1;
    }
    for (size_t i = 0; i < total; i++) {
        if (fputc(img->px[i].r, fp) == EOF ||
            fputc(img->px[i].g, fp) == EOF ||
            fputc(img->px[i].b, fp) == EOF) {
            fclose(fp);
            return -1;
        }
    }
    return fclose(fp) == 0 ? 0 : -1;
}

int zxn_image_crop_aspect(const zxn_image_t *src, int target_w, int target_h,
                          zxn_image_t *out)
{
    int width, height, left = 0, top = 0, new_w, new_h;
    double current_ratio, target_ratio;
    zxn_image_t dst;
    if (!src || !src->px || !out || src->w <= 0 || src->h <= 0 ||
        target_w <= 0 || target_h <= 0)
        return -1;
    width = src->w;
    height = src->h;
    current_ratio = (double)width / (double)height;
    target_ratio = (double)target_w / (double)target_h;
    if (fabs(current_ratio - target_ratio) < 1e-6) {
        dst = zxn_image_alloc(width, height);
        if (!dst.px) return -1;
        memcpy(dst.px, src->px, (size_t)width * (size_t)height * sizeof(*dst.px));
        *out = dst;
        return 0;
    }
    if (current_ratio > target_ratio) {
        new_w = (int)rint(height * target_ratio);
        left = (width - new_w) / 2;
        new_h = height;
    } else {
        new_h = (int)rint(width / target_ratio);
        top = (height - new_h) / 2;
        new_w = width;
    }
    if (new_w <= 0 || new_h <= 0 || new_w > width || new_h > height)
        return -1;
    dst = zxn_image_alloc(new_w, new_h);
    if (!dst.px)
        return -1;
    for (int y = 0; y < new_h; y++)
        for (int x = 0; x < new_w; x++)
            dst.px[(size_t)y * (size_t)new_w + (size_t)x] =
                src->px[(size_t)(y + top) * (size_t)width + (size_t)(x + left)];
    *out = dst;
    return 0;
}

int zxn_image_resize(const zxn_image_t *src, int w, int h, zxn_image_t *out)
{
    zxn_image_t dst;
    if (!src || !src->px || !out || w <= 0 || h <= 0 || src->w <= 0 || src->h <= 0)
        return -1;
    dst = zxn_image_alloc(w, h);
    if (!dst.px)
        return -1;
    for (int y = 0; y < h; y++) {
        double fy = ((double)y + 0.5) * (double)src->h / (double)h - 0.5;
        int y0 = (int)floor(fy);
        double wy = fy - (double)y0;
        int y1 = y0 + 1;
        if (y0 < 0) { y0 = 0; wy = 0.0; }
        if (y1 >= src->h) { y1 = src->h - 1; }
        if (y0 >= src->h) { y0 = src->h - 1; wy = 0.0; }
        for (int x = 0; x < w; x++) {
            double fx = ((double)x + 0.5) * (double)src->w / (double)w - 0.5;
            int x0 = (int)floor(fx);
            double wx = fx - (double)x0;
            int x1 = x0 + 1;
            zxn_rgb_t p00, p10, p01, p11, top, bot, res;
            if (x0 < 0) { x0 = 0; wx = 0.0; }
            if (x1 >= src->w) { x1 = src->w - 1; }
            if (x0 >= src->w) { x0 = src->w - 1; wx = 0.0; }
            p00 = src->px[(size_t)y0 * (size_t)src->w + (size_t)x0];
            p10 = src->px[(size_t)y0 * (size_t)src->w + (size_t)x1];
            p01 = src->px[(size_t)y1 * (size_t)src->w + (size_t)x0];
            p11 = src->px[(size_t)y1 * (size_t)src->w + (size_t)x1];
            top.r = (uint8_t)rint((1.0 - wx) * p00.r + wx * p10.r);
            top.g = (uint8_t)rint((1.0 - wx) * p00.g + wx * p10.g);
            top.b = (uint8_t)rint((1.0 - wx) * p00.b + wx * p10.b);
            bot.r = (uint8_t)rint((1.0 - wx) * p01.r + wx * p11.r);
            bot.g = (uint8_t)rint((1.0 - wx) * p01.g + wx * p11.g);
            bot.b = (uint8_t)rint((1.0 - wx) * p01.b + wx * p11.b);
            res.r = (uint8_t)rint((1.0 - wy) * top.r + wy * bot.r);
            res.g = (uint8_t)rint((1.0 - wy) * top.g + wy * bot.g);
            res.b = (uint8_t)rint((1.0 - wy) * top.b + wy * bot.b);
            dst.px[(size_t)y * (size_t)w + (size_t)x] = res;
        }
    }
    *out = dst;
    return 0;
}

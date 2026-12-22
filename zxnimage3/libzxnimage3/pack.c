#include "zxnimage3.h"
#include <stdlib.h>
#include <string.h>

uint8_t *pack_pal(pal_t pal, size_t *out_len) {
    if (!pal.dat || pal.l == 0)
        return NULL;

    int is_9bit = pal.x9bit ? 1 : 0;
    size_t bpe = is_9bit ? 2u : 1u;
    size_t len = (size_t)pal.l * bpe;
    uint8_t *buf = malloc(len);
    if (!buf)
        return NULL;

    for (size_t i = 0; i < pal.l; i++) {
        rgba_t c = pal.dat[i];
        unsigned r3 = ((unsigned)c.r * 7u + 127u) / 255u;
        unsigned g3 = ((unsigned)c.g * 7u + 127u) / 255u;
        if (is_9bit) {
            unsigned b3 = ((unsigned)c.b * 7u + 127u) / 255u;
            buf[i * 2 + 0] = (uint8_t)((r3 << 5) | (g3 << 2) | (b3 >> 1));
            buf[i * 2 + 1] = (uint8_t)(b3 & 1u);
        } else {
            unsigned b2 = ((unsigned)c.b * 3u + 127u) / 255u;
            buf[i] = (uint8_t)((r3 << 5) | (g3 << 2) | b2);
        }
    }

    if (out_len)
        *out_len = len;
    return buf;
}

uint8_t *pack_ula(const uint8_t *bits, int w, int h, size_t *out_len) {
    if (!bits || w <= 0 || h <= 0 || (w % 8) != 0)
        return NULL;

    int bpr = w / 8;
    size_t len = (size_t)bpr * (size_t)h;
    uint8_t *out = calloc(len, 1);
    if (!out)
        return NULL;

    for (int y = 0; y < h; y++) {
        for (int cx = 0; cx < bpr; cx++) {
            uint8_t byte = 0;
            for (int bit = 0; bit < 8; bit++) {
                if (bits[(size_t)y * (size_t)w + (size_t)(cx * 8 + bit)])
                    byte |= (uint8_t)(1u << (7 - bit));
            }
            out[(size_t)y * (size_t)bpr + (size_t)cx] = byte;
        }
    }

    if (out_len)
        *out_len = len;
    return out;
}

uint8_t *pack_attr(const uint8_t *attrs, int cols, int rows, ulactx_t ula, size_t *out_len) {
    (void)ula;
    if (!attrs || cols <= 0 || rows <= 0)
        return NULL;

    size_t len = (size_t)cols * (size_t)rows;
    uint8_t *out = malloc(len);
    if (!out)
        return NULL;

    memcpy(out, attrs, len);
    if (out_len)
        *out_len = len;
    return out;
}

uint8_t *reorder_rows(const uint8_t *src, size_t row_bytes, int h, int order) {
    if (!src || row_bytes == 0 || h <= 0)
        return NULL;

    size_t total = row_bytes * (size_t)h;
    uint8_t *out = malloc(total);
    if (!out)
        return NULL;

    if (order == ORDER_SPECTRUM) {
        if (h != 192) {
            free(out);
            return NULL;
        }
        for (int y = 0; y < 192; y++) {
            int third = (y >> 6) & 3;
            int row   = (y >> 3) & 7;
            int line  = y & 7;
            int dst_y = (third << 6) | (line << 3) | row;
            memcpy(out + (size_t)dst_y * row_bytes,
                   src + (size_t)y * row_bytes,
                   row_bytes);
        }
        return out;
    }

    /* ORDER_LINEAR (and ORDER_SHR placeholder until its row map is defined) */
    memcpy(out, src, total);
    return out;
}

uint8_t *reorder_cells(const uint8_t *src, int cols, int rows, int order) {
    (void)order;
    if (!src || cols <= 0 || rows <= 0)
        return NULL;

    size_t total = (size_t)cols * (size_t)rows;
    uint8_t *out = malloc(total);
    if (!out)
        return NULL;

    memcpy(out, src, total);
    return out;
}

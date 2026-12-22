#include "zxnimage3.h"
#include <stdlib.h>

static int clamp_i(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static uint32_t rgb_dist2_f(int r, int g, int b, rgba_t c) {
    int dr = r - (int)c.r;
    int dg = g - (int)c.g;
    int db = b - (int)c.b;
    return (uint32_t)(dr * dr + dg * dg + db * db);
}

static void attr_pair(uint8_t attr, pal_t pal, ulactx_t ula, rgba_t *ink, rgba_t *pap) {
    if (ula.ulanext) {
        uint32_t ink_n = ula.ink_colors ? ula.ink_colors : 16u;
        if (ink_n == 256u) {
            *ink = pal.dat[attr % pal.l];
            *pap = (pal.l > 256u) ? pal.dat[256] : pal.dat[0];
        } else {
            uint8_t shift = 0;
            uint32_t m = ink_n - 1u;
            while (m > 0u) { shift++; m >>= 1; }
            uint32_t i_idx = attr & (ink_n - 1u);
            uint32_t p_idx = ink_n + (attr >> shift);
            *ink = pal.dat[i_idx % pal.l];
            *pap = pal.dat[p_idx % pal.l];
        }
    } else if (ula.ulaplus && pal.l >= 64u) {
        int clut = (attr >> 6) & 3;
        int p = (attr >> 3) & 7;
        int i = attr & 7;
        *ink = pal.dat[clut * 16 + i];
        *pap = pal.dat[clut * 16 + 8 + p];
    } else {
        int base = ((attr >> 6) & 1) ? 8 : 0;
        int p = (attr >> 3) & 7;
        int i = attr & 7;
        *ink = pal.dat[(base + i) % pal.l];
        *pap = pal.dat[(base + p) % pal.l];
    }
}

uint8_t *dither_ixed(rgb_t img, const uint8_t *attrs, pal_t pal, ulactx_t ula) {
    if (!img.px || !attrs || !pal.dat || img.w <= 0 || img.h <= 0 || pal.l == 0)
        return NULL;

    size_t total = (size_t)img.w * (size_t)img.h;
    int cols = img.w / 8;
    int *buf = malloc(total * 3 * sizeof(*buf));
    uint8_t *bits = calloc(total, sizeof(*bits));
    if (!buf || !bits) {
        free(buf);
        free(bits);
        return NULL;
    }

    for (size_t i = 0; i < total; i++) {
        buf[i * 3 + 0] = img.px[i].r;
        buf[i * 3 + 1] = img.px[i].g;
        buf[i * 3 + 2] = img.px[i].b;
    }

    for (int y = 0; y < img.h; y++) {
        int dir = (y & 1) ? -1 : 1;
        int x_start = (dir > 0) ? 0 : (img.w - 1);
        int x_end   = (dir > 0) ? img.w : -1;

        for (int x = x_start; x != x_end; x += dir) {
            size_t idx = (size_t)y * (size_t)img.w + (size_t)x;
            int r = clamp_i(buf[idx * 3 + 0], 0, 255);
            int g = clamp_i(buf[idx * 3 + 1], 0, 255);
            int b = clamp_i(buf[idx * 3 + 2], 0, 255);

            uint8_t attr = attrs[(y / 8) * cols + (x / 8)];
            rgba_t ink, pap;
            attr_pair(attr, pal, ula, &ink, &pap);

            uint32_t di = rgb_dist2_f(r, g, b, ink);
            uint32_t dp = rgb_dist2_f(r, g, b, pap);
            rgba_t chosen = (di <= dp) ? ink : pap;
            bits[idx] = (di <= dp) ? 1u : 0u;

            int er = r - (int)chosen.r;
            int eg = g - (int)chosen.g;
            int eb = b - (int)chosen.b;

            /* Floyd-Steinberg diffusion (7/16, 3/16, 5/16, 1/16) */
            int nx = x + dir;
            if (nx >= 0 && nx < img.w) {
                size_t ni = (size_t)y * (size_t)img.w + (size_t)nx;
                buf[ni * 3 + 0] += (er * 7) / 16;
                buf[ni * 3 + 1] += (eg * 7) / 16;
                buf[ni * 3 + 2] += (eb * 7) / 16;
            }
            if (y + 1 < img.h) {
                int bx = x - dir;
                if (bx >= 0 && bx < img.w) {
                    size_t ni = (size_t)(y + 1) * (size_t)img.w + (size_t)bx;
                    buf[ni * 3 + 0] += (er * 3) / 16;
                    buf[ni * 3 + 1] += (eg * 3) / 16;
                    buf[ni * 3 + 2] += (eb * 3) / 16;
                }
                {
                    size_t ni = (size_t)(y + 1) * (size_t)img.w + (size_t)x;
                    buf[ni * 3 + 0] += (er * 5) / 16;
                    buf[ni * 3 + 1] += (eg * 5) / 16;
                    buf[ni * 3 + 2] += (eb * 5) / 16;
                }
                if (nx >= 0 && nx < img.w) {
                    size_t ni = (size_t)(y + 1) * (size_t)img.w + (size_t)nx;
                    buf[ni * 3 + 0] += (er * 1) / 16;
                    buf[ni * 3 + 1] += (eg * 1) / 16;
                    buf[ni * 3 + 2] += (eb * 1) / 16;
                }
            }
        }
    }

    free(buf);
    return bits;
}

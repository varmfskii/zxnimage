#include "zxnimage3.h"
#include <stdlib.h>

static uint32_t rgb_dist2(rgba_t a, rgba_t b) {
    int dr = (int)a.r - (int)b.r;
    int dg = (int)a.g - (int)b.g;
    int db = (int)a.b - (int)b.b;
    return (uint32_t)(dr * dr + dg * dg + db * db);
}

static uint32_t cell_error(const rgba_t cell[64], rgba_t ink, rgba_t pap) {
    uint32_t err = 0;
    for (int i = 0; i < 64; i++) {
        uint32_t di = rgb_dist2(cell[i], ink);
        uint32_t dp = rgb_dist2(cell[i], pap);
        err += (di < dp) ? di : dp;
    }
    return err;
}

uint8_t *solve_attrs(rgb_t img, pal_t pal, ulactx_t ula) {
    if (!img.px || !pal.dat || img.w <= 0 || img.h <= 0 || pal.l == 0)
        return NULL;

    int cols = img.w / 8;
    int rows = img.h / 8;
    if (cols <= 0 || rows <= 0)
        return NULL;

    uint8_t *attrs = calloc((size_t)(cols * rows), sizeof(*attrs));
    if (!attrs)
        return NULL;

    rgba_t cell[64];

    for (int cy = 0; cy < rows; cy++) {
        for (int cx = 0; cx < cols; cx++) {
            for (int py = 0; py < 8; py++) {
                int y = cy * 8 + py;
                for (int px = 0; px < 8; px++) {
                    int x = cx * 8 + px;
                    cell[py * 8 + px] = img.px[y * img.w + x];
                }
            }

            uint32_t best_err = 0xffffffffu;
            uint8_t best_attr = 0u;

            if (ula.ulanext) {
                uint32_t ink_n = ula.ink_colors ? ula.ink_colors : 16u;
                uint32_t pap_n = ula.pap_colors ? ula.pap_colors : 16u;
                if (ink_n > pal.l) ink_n = pal.l;

                uint32_t pap_base = (ink_n == 256u) ? 0u : ink_n;
                if (pap_base >= pal.l) pap_base = 0u;
                if (pap_base + pap_n > pal.l) pap_n = pal.l - pap_base;
                if (pap_n == 0u) pap_n = 1u;

                for (uint32_t p = 0; p < pap_n; p++) {
                    rgba_t pc = pal.dat[pap_base + p];
                    for (uint32_t i = 0; i < ink_n; i++) {
                        uint32_t err = cell_error(cell, pal.dat[i], pc);
                        if (err < best_err) {
                            best_err = err;
                            if (ink_n == 256u) {
                                best_attr = (uint8_t)i;
                            } else {
                                /* paper bits above ink mask */
                                uint8_t shift = 0;
                                uint32_t m = ink_n - 1u;
                                while (m > 0u) { shift++; m >>= 1; }
                                best_attr = (uint8_t)((p << shift) | i);
                            }
                        }
                    }
                }
            } else if (ula.ulaplus && pal.l >= 64u) {
                for (int clut = 0; clut < 4; clut++) {
                    int base = clut * 16;
                    for (int p = 0; p < 8; p++) {
                        rgba_t pc = pal.dat[base + 8 + p];
                        for (int i = 0; i < 8; i++) {
                            uint32_t err = cell_error(cell, pal.dat[base + i], pc);
                            if (err < best_err) {
                                best_err = err;
                                best_attr = (uint8_t)((clut << 6) | (p << 3) | i);
                            }
                        }
                    }
                }
            } else {
                /* Classic ULA: normal bank (0..7) or bright bank (8..15) */
                int max_bank = (pal.l >= 16u) ? 2 : 1;
                for (int bank = 0; bank < max_bank; bank++) {
                    int base = bank * 8;
                    for (int p = 0; p < 8 && (base + p) < pal.l; p++) {
                        rgba_t pc = pal.dat[base + p];
                        for (int i = 0; i < 8 && (base + i) < pal.l; i++) {
                            uint32_t err = cell_error(cell, pal.dat[base + i], pc);
                            if (err < best_err) {
                                best_err = err;
                                best_attr = (uint8_t)((bank << 6) | (p << 3) | i);
                            }
                        }
                    }
                }
            }

            attrs[cy * cols + cx] = best_attr;
        }
    }

    return attrs;
}

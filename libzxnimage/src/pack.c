#include "zxnimage.h"
#include <string.h>

static int interleaved_offset(int y, int bx)
{
    return ((y & 0xC0) << 5) | ((y & 0x07) << 8) | ((y & 0x38) << 2) | bx;
}

int zxn_pack_zx_screen(const uint8_t *bitmap_grid, const uint8_t *attr_grid,
                       uint8_t *out)
{
    if (!bitmap_grid || !attr_grid || !out)
        return -1;
    memset(out, 0, 6912);
    for (int by = 0; by < 24; by++) {
        for (int bx = 0; bx < 32; bx++) {
            const uint8_t *cell = bitmap_grid + ((size_t)by * 32 + (size_t)bx) * 8;
            for (int dy = 0; dy < 8; dy++) {
                int y = by * 8 + dy;
                out[interleaved_offset(y, bx)] = cell[dy];
            }
            out[6144 + (size_t)by * 32 + (size_t)bx] = attr_grid[(size_t)by * 32 + (size_t)bx];
        }
    }
    return 0;
}

int zxn_pack_shc_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows,
                        uint8_t *out)
{
    if (!bitmap_grid || !attr_rows || !out)
        return -1;
    memset(out, 0, 12288);
    for (int by = 0; by < 24; by++) {
        for (int bx = 0; bx < 32; bx++) {
            const uint8_t *cell = bitmap_grid + ((size_t)by * 32 + (size_t)bx) * 8;
            for (int dy = 0; dy < 8; dy++) {
                int y = by * 8 + dy;
                int off = interleaved_offset(y, bx);
                out[off] = cell[dy];
                out[6144 + off] = attr_rows[(size_t)y * 32 + (size_t)bx];
            }
        }
    }
    return 0;
}

int zxn_pack_mlt_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows,
                        uint8_t *out)
{
    if (!bitmap_grid || !attr_rows || !out)
        return -1;
    memset(out, 0, 12288);
    for (int y = 0; y < 192; y++) {
        int by = y / 8, dy = y % 8;
        for (int bx = 0; bx < 32; bx++) {
            const uint8_t *cell = bitmap_grid + ((size_t)by * 32 + (size_t)bx) * 8;
            out[interleaved_offset(y, bx)] = cell[dy];
            out[6144 + (size_t)y * 32 + (size_t)bx] = attr_rows[(size_t)y * 32 + (size_t)bx];
        }
    }
    return 0;
}

int zxn_pack_mc_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows,
                       uint8_t *out)
{
    if (!bitmap_grid || !attr_rows || !out)
        return -1;
    memset(out, 0, 12288);
    for (int y = 0; y < 192; y++) {
        int by = y / 8, dy = y % 8;
        for (int bx = 0; bx < 32; bx++) {
            const uint8_t *cell = bitmap_grid + ((size_t)by * 32 + (size_t)bx) * 8;
            out[(size_t)y * 32 + (size_t)bx] = cell[dy];
            out[6144 + (size_t)y * 32 + (size_t)bx] = attr_rows[(size_t)y * 32 + (size_t)bx];
        }
    }
    return 0;
}

int zxn_pack_shr_screen(const uint8_t *linear_bitmap, uint8_t *out)
{
    if (!linear_bitmap || !out)
        return -1;
    memset(out, 0, 12288);
    for (int y = 0; y < 192; y++) {
        int src_row = y * 64;
        for (int pair_idx = 0; pair_idx < 32; pair_idx++) {
            int off = interleaved_offset(y, pair_idx);
            out[off] = linear_bitmap[src_row + pair_idx * 2];
            out[6144 + off] = linear_bitmap[src_row + pair_idx * 2 + 1];
        }
    }
    return 0;
}

int zxn_pack_sl2_320x256_linear(const uint8_t *indices, uint8_t *out)
{
    if (!indices || !out)
        return -1;
    for (int x = 0; x < 320; x++)
        for (int y = 0; y < 256; y++)
            out[(size_t)x * 256 + (size_t)y] = indices[(size_t)y * 320 + (size_t)x];
    return 0;
}

int zxn_pack_sl2_640x256_linear(const uint8_t *nibble_grid, uint8_t *out)
{
    if (!nibble_grid || !out)
        return -1;
    for (int x = 0; x < 640; x += 2)
        for (int y = 0; y < 256; y++) {
            uint8_t hi = (uint8_t)(nibble_grid[(size_t)y * 640 + (size_t)x] & 0x0F);
            uint8_t lo = (uint8_t)(nibble_grid[(size_t)y * 640 + (size_t)x + 1] & 0x0F);
            out[(size_t)(x / 2) * 256 + (size_t)y] = (uint8_t)((hi << 4) | lo);
        }
    return 0;
}

int zxn_pack_nibbles(const uint8_t *nibble_grid, int w, int h, uint8_t *out)
{
    if (!nibble_grid || !out || w <= 0 || h <= 0 || w % 2 != 0)
        return -1;
    int rb = w / 2;
    for (int y = 0; y < h; y++)
        for (int bx = 0; bx < rb; bx++) {
            uint8_t hi = (uint8_t)(nibble_grid[(size_t)y * (size_t)w + (size_t)bx * 2] & 0x0F);
            uint8_t lo = (uint8_t)(nibble_grid[(size_t)y * (size_t)w + (size_t)bx * 2 + 1] & 0x0F);
            out[(size_t)y * (size_t)rb + (size_t)bx] = (uint8_t)((hi << 4) | lo);
        }
    return 0;
}

int zxn_encode_palette_bytes(const zxn_rgb_t *pal, int n, int bits,
                             uint8_t *out, size_t *out_len)
{
    if (!pal || !out || (bits != 8 && bits != 9) || n < 1 || n > ZXN_MAX_PALETTE_COLORS)
        return -1;
    size_t pos = 0;
    for (int i = 0; i < n; i++) {
        if (bits == 9) {
            uint8_t b0, b1;
            zxn_rgb_to_9bit_bytes(pal[i], &b0, &b1);
            out[pos++] = b0;
            out[pos++] = b1;
        } else {
            out[pos++] = zxn_rgb_to_8bit_byte(pal[i]);
        }
    }
    if (out_len) *out_len = pos;
    return 0;
}

int zxn_build_ulanext_extension(uint8_t mask, const zxn_rgb_t *ink_bank, int ink_n,
                                const zxn_rgb_t *paper_bank, int paper_n,
                                int bits, uint8_t *out, size_t *out_len)
{
    int n_ink, n_pap;
    if (!out || zxn_ulanext_tier(mask, &n_ink, &n_pap) != 0)
        return -1;
    if (bits != 8 && bits != 9)
        return -1;
    if ((n_ink > 0 && (!ink_bank || ink_n <= 0)) || (n_pap > 0 && (!paper_bank || paper_n <= 0)))
        return -1;
    size_t pos = 0;
    out[pos++] = mask;
    for (int i = 0; i < n_ink; i++) {
        zxn_rgb_t c = ink_bank[i % ink_n];
        if (bits == 9) {
            uint8_t b0, b1;
            zxn_rgb_to_9bit_bytes(c, &b0, &b1);
            out[pos++] = b0;
            out[pos++] = b1;
        } else {
            out[pos++] = zxn_rgb_to_8bit_byte(c);
        }
    }
    if (mask == 0xFF) {
        out[pos++] = zxn_rgb_to_8bit_byte(paper_bank[0]);
    } else {
        for (int j = 0; j < n_pap; j++) {
            zxn_rgb_t c = paper_bank[j % paper_n];
            if (bits == 9) {
                uint8_t b0, b1;
                zxn_rgb_to_9bit_bytes(c, &b0, &b1);
                out[pos++] = b0;
                out[pos++] = b1;
            } else {
                out[pos++] = zxn_rgb_to_8bit_byte(c);
            }
        }
    }
    if (out_len) *out_len = pos;
    return 0;
}

int zxn_build_ulaplus_extension(const zxn_rgb_t pal64[64], uint8_t out[64])
{
    if (!pal64 || !out)
        return -1;
    for (int i = 0; i < 64; i++)
        out[i] = zxn_rgb_to_ulaplus_byte(pal64[i]);
    return 0;
}

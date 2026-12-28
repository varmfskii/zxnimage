/* Helper for tests/compare_python.py: dump deterministic C outputs as files. */
#include "../zxnimage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int write_bin(const char *dir, const char *name, const void *data, size_t len)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    FILE *fp = fopen(path, "wb");
    if (!fp) return -1;
    int rc = fwrite(data, 1, len, fp) == len ? 0 : -1;
    fclose(fp);
    return rc;
}

static int write_rgb(const char *dir, const char *name, const rgba_t *c, int n)
{
    uint8_t *buf = malloc((size_t)n * 3);
    for (int i = 0; i < n; i++) {
        buf[i * 3 + 0] = c[i].p[R];
        buf[i * 3 + 1] = c[i].p[G];
        buf[i * 3 + 2] = c[i].p[B];
    }
    int rc = write_bin(dir, name, buf, (size_t)n * 3);
    free(buf);
    return rc;
}

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    const char *img_path = argv[1], *dir = argv[2];
    rgb_t img;
    if (zxn_image_load_ppm(img_path, &img) != 0) return 3;
    rgba_t pal[16];
    int pn = 0;
    if (zxn_build_indexed_palette(&img, 16, pal, &pn) != 0 || pn != 16) return 4;
    write_rgb(dir, "pal_indexed16.rgb", pal, 16);
    rgba_t tmp[ZXN_MAX_PALETTE_COLORS];
    if (zxn_build_nodither_palette(&img, 16, tmp, &pn) != 0) return 4;
    write_rgb(dir, "pal_nodither16.rgb", tmp, pn);
    if (zxn_build_corner_mediancut_palette(&img, 16, tmp, &pn) != 0) return 4;
    write_rgb(dir, "pal_corner16.rgb", tmp, pn);

    uint8_t *idx = malloc(256 * 192);
    if (zxn_legacy_dither_indexed(&img, pal, 16, "bayer", 128.0, idx, NULL) != 0) return 5;
    write_bin(dir, "legacy_indexed_bayer.bin", idx, 256 * 192);
    if (zxn_legacy_dither_indexed(&img, pal, 16, "floyd-steinberg", 128.0, idx, NULL) != 0) return 5;
    write_bin(dir, "legacy_indexed_fs.bin", idx, 256 * 192);
    if (zxn_legacy_dither_indexed(&img, pal, 16, "atkinson", 128.0, idx, NULL) != 0) return 5;
    write_bin(dir, "legacy_indexed_atkinson.bin", idx, 256 * 192);
    if (zxn_legacy_dither_indexed(&img, pal, 16, "none", 128.0, idx, NULL) != 0) return 5;
    write_bin(dir, "legacy_indexed_none.bin", idx, 256 * 192);

    uint8_t *packed = malloc(128 * 192), *nib = malloc(256 * 192);
    if (zxn_legacy_dither_nibble(&img, pal, 16, "bayer", 128.0, packed, nib, NULL) != 0) return 5;
    write_bin(dir, "legacy_nibble_bayer.bin", packed, 128 * 192);
    free(packed);
    free(nib);

    zxn_attr_ctx_t ctx;
    if (zxn_attr_ctx_init(&ctx) != 0) return 6;
    uint8_t attrs[24 * 32], scan[192 * 32], grid[24 * 32 * 8], grid2[24 * 32 * 8];
    if (zxn_choose_attributes(&img, &ctx, 0, attrs) != 24) return 6;
    write_bin(dir, "attrs_classic_scr.bin", attrs, 24 * 32);
    if (zxn_expand_attributes_to_scanlines(attrs, 24, 0, scan) != 0) return 6;
    if (zxn_legacy_dither_ordered_bayer(&img, scan, &ctx, 1, grid, NULL) != 0) return 6;
    write_bin(dir, "legacy_ordered_bayer.bin", grid, 24 * 32 * 8);
    if (zxn_legacy_dither_error_diffusion(&img, scan, &ctx, "floyd-steinberg", 128.0, grid2, NULL) != 0)
        return 6;
    write_bin(dir, "legacy_error_fs.bin", grid2, 24 * 32 * 8);
    uint8_t scr[6912];
    if (zxn_pack_zx_screen(grid, attrs, scr) != 0) return 7;
    write_bin(dir, "packed_scr.bin", scr, 6912);

    static const char *algos[] = {
        "none", "bayer2", "bayer4", "bayer8", "bayer16", "halftone4",
        "floyd-steinberg", "jarvis", "stucki", "burkes", "sierra", "sierra2",
        "sierra-lite", "atkinson", "riemersma"
    };
    for (size_t a = 0; a < sizeof(algos) / sizeof(algos[0]); a++) {
        zxn_dither_options_t opt;
        if (zxn_dither_options_init(&opt, algos[a]) != 0) return 8;
        if (zxn_dither_palette(&img, pal, 16, &opt, idx, NULL) != 0) return 8;
        char name[128];
        snprintf(name, sizeof(name), "new_pal_%s.bin", algos[a]);
        write_bin(dir, name, idx, 256 * 192);
    }

    /* pairs with flat black/white */
    {
        size_t n = 256 * 192;
        rgba_t *ink = malloc(n * sizeof(*ink));
        rgba_t *paper = malloc(n * sizeof(*paper));
        uint8_t *mask = malloc(n);
        for (size_t i = 0; i < n; i++) { ink[i] = pal[15]; paper[i] = pal[0]; }
        zxn_dither_options_t opt;
        zxn_dither_options_init(&opt, "floyd-steinberg");
        if (zxn_dither_pairs(&img, ink, paper, &opt, mask, NULL) != 0) return 9;
        write_bin(dir, "new_pairs_fs.bin", mask, n);
        zxn_dither_options_init(&opt, "bayer8");
        if (zxn_dither_pairs(&img, ink, paper, &opt, mask, NULL) != 0) return 9;
        write_bin(dir, "new_pairs_bayer8.bin", mask, n);
        free(ink); free(paper); free(mask);
    }

    /* legacy ULANext banks 0x07 */
    {
        zxn_palette_options_t opt;
        zxn_palette_options_default(&opt);
        opt.ulanext_mask = 0x07;
        opt.method = ZXN_METHOD_LEGACY;
        opt.assign = 0;
        zxn_palette_result_t res;
        if (zxn_choose_palette(&img, &opt, &res) != 0) return 10;
        write_rgb(dir, "legacy_bank_ink07.rgb", res.ink_bank.dat, res.ink_bank.l);
        write_rgb(dir, "legacy_bank_paper07.rgb", res.paper_bank.dat, res.paper_bank.l);
        zxn_palette_result_free(&res);
    }

    zxn_attr_ctx_free(&ctx);
    free(idx);
    zxn_image_free(&img);
    return 0;
}

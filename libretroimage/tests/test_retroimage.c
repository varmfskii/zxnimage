#include "retroimage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
static int checks = 0;

#define CHECK(cond, msg) do { \
    checks++; \
    if (!(cond)) { \
        failures++; \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, msg); \
    } \
} while (0)

static int rgb_eq(rgba_t a, rgba_t b)
{
    return a.p[R] == b.p[R] && a.p[G] == b.p[G] && a.p[B] == b.p[B];
}

static rgb_t make_image(int w, int h)
{
    rgb_t img = retro_image_alloc(w, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            rgba_t c;
            c.p[R] = (uint8_t)(x * 255 / (w - 1));
            c.p[G] = (uint8_t)(y * 255 / (h - 1));
            c.p[B] = (uint8_t)((x + y) & 1 ? 255 : 0);
            c.p[A] = 255;
            img.dat[0][(size_t)y * (size_t)w + (size_t)x] = c;
        }
    return img;
}

int main(void)
{
    rgba_t c = retro_quantize_9bit((rgba_t){.p = {128, 128, 128, 255}});
    CHECK(c.p[R] == 146 && c.p[G] == 146 && c.p[B] == 146, "quantize 9-bit");
    CHECK(retro_rgb_to_8bit_byte((rgba_t){.p = {255, 0, 0, 255}}) == 0xE0,
          "8-bit red byte");
    uint8_t b0, b1;
    retro_rgb_to_9bit_bytes((rgba_t){.p = {255, 0, 255, 255}}, &b0, &b1);
    c = retro_9bit_bytes_to_rgb(b0, b1);
    CHECK(c.p[R] == 255 && c.p[G] == 0 && c.p[B] == 255, "9-bit roundtrip");
    CHECK(strcmp(retro_dither_canonical("fs"), "floyd-steinberg") == 0,
          "dither alias");
    CHECK(retro_dither_classify("bayer8") == 1, "dither classify");

    rgb_t img = make_image(64, 48);
    CHECK(img.x == 64 && img.y == 48 && img.dat != NULL, "image alloc");
    rgba_t pal[16];
    int n = 0;
    CHECK(retro_build_kmeans_palette(&img, 16, 9, RETRO_METRIC_OKLAB,
                                     0.0, 0, pal, &n) == 0 && n == 16,
          "kmeans palette");

    retro_palette_options_t popt;
    retro_palette_options_default(&popt);
    CHECK(strcmp(retro_palette_resolve_method(&popt), "kmeans") == 0,
          "palette resolve auto");
    popt.size = 8;
    popt.method = RETRO_METHOD_LEGACY;
    popt.dither = "none";
    retro_palette_result_t pres;
    CHECK(retro_choose_palette(&img, &popt, &pres) == 0 && pres.palette.l == 8,
          "choose palette");
    retro_palette_result_free(&pres);

    retro_dither_options_t opt;
    CHECK(retro_dither_options_init(&opt, "floyd-steinberg") == 0,
          "dither options");
    uint8_t *idx = malloc(64 * 48);
    CHECK(retro_dither_palette(&img, pal, 16, &opt, idx, NULL) == 0,
          "dither palette");
    for (int i = 0; i < 64 * 48; i++)
        if (idx[i] >= 16) { CHECK(0, "dither index range"); break; }
    free(idx);

    rgba_t cell_ink[48], cell_paper[48];
    for (int i = 0; i < 48; i++) {
        cell_ink[i] = (rgba_t){.p = {0, 0, 0, 255}};
        cell_paper[i] = (rgba_t){.p = {255, 255, 255, 255}};
    }
    uint8_t mask[64 * 48];
    CHECK(retro_dither_cells(&img, cell_ink, cell_paper, 8, 8, &opt,
                             mask, NULL) == 0, "dither cells");
    for (int i = 0; i < 64 * 48; i++)
        if (mask[i] > 1) { CHECK(0, "cell mask range"); break; }
    CHECK(retro_legacy_dither_cells(&img, cell_ink, cell_paper, 8, 8,
                                    "bayer", 128.0, mask, NULL) == 0,
          "legacy dither cells");

    int ranks[16];
    retro_halftone4_ranks(ranks);
    CHECK(ranks[0] == 12 && ranks[5] == 0, "halftone ranks");

    uint8_t nib[4] = {1, 2, 3, 4}, packed[2] = {0, 0};
    CHECK(retro_pack_nibbles(nib, 4, 1, packed) == 0 &&
          packed[0] == 0x12 && packed[1] == 0x34, "pack nibbles");

    CHECK(retro_image_save_ppm("/tmp/retro_test.ppm", &img) == 0, "save ppm");
    rgb_t loaded = {0};
    CHECK(retro_image_load_ppm("/tmp/retro_test.ppm", &loaded) == 0 &&
          loaded.x == 64 && loaded.y == 48 &&
          rgb_eq(loaded.dat[0][0], img.dat[0][0]), "load ppm");
    retro_image_free(&loaded);

    pal_t oldpal = new_pal(1);
    oldpal.dat[0] = (rgba_t){.p = {1, 2, 3, 255}};
    CHECK(palix((rgba_t){.p = {0, 0, 0, 255}}, oldpal) == 0, "old palix");
    free_pal(oldpal);

    retro_image_free(&img);

    const retro_version_t *ver = retro_version_info();
    CHECK(ver == &retro_image_version, "version data pointer");
    CHECK(ver->code == RETROIMAGE_VERSION && ver->major == 3 &&
          ver->minor == 0 && ver->patch == 0, "version data values");
    CHECK(strcmp(ver->name, "libretroimage") == 0 &&
          strcmp(ver->string, RETROIMAGE_VERSION_STRING) == 0 &&
          strcmp(ver->date, RETROIMAGE_DATE) == 0, "version data strings");
    CHECK(libretroimagever(0) == (int)RETROIMAGE_VERSION,
          "libretroimagever value");
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

#include "conv.h"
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

static int rgb_eq(rgba_t a, rgba_t b) {
    return a.p[R] == b.p[R] && a.p[G] == b.p[G] && a.p[B] == b.p[B];
}

static void write_file(const char *path, const void *data, size_t len) {
    FILE *fp = fopen(path, "wb");
    if (!fp) {
        failures++;
        fprintf(stderr, "cannot create %s\n", path);
        return;
    }
    if (len > 0)
        fwrite(data, 1, len, fp);
    fclose(fp);
}

static void test_text_format(void) {
    const char *txt =
        "# comment\n"
        "; another comment\n"
        "JASC-PAL\n"
        "0100\n"
        "4\n"
        "0, 0, 0\n"
        "255 0 0\n"
        "0 255 0\n"
        "0 0 255\n";
    write_file("/tmp/pal_test_text.pal", txt, strlen(txt));
    rgba_t pal[ZXN_MAX_PALETTE_COLORS];
    int n = 0;
    CHECK(conv_palette_load("/tmp/pal_test_text.pal", pal,
                        ZXN_MAX_PALETTE_COLORS, &n) == 0, "text load");
    CHECK(n == 4, "text count");
    CHECK(rgb_eq(pal[0], (rgba_t){.p = {0, 0, 0, 255}}), "text color 0");
    CHECK(rgb_eq(pal[1], (rgba_t){.p = {255, 0, 0, 255}}), "text color 1");
    CHECK(rgb_eq(pal[2], (rgba_t){.p = {0, 255, 0, 255}}), "text color 2");
    CHECK(rgb_eq(pal[3], (rgba_t){.p = {0, 0, 255, 255}}), "text color 3");
}

static void test_raw8_format(void) {
    uint8_t raw[4] = {0x00, 0xE0, 0x03, 0xFF};
    write_file("/tmp/pal_test_raw8.pal", raw, sizeof(raw));
    rgba_t pal[ZXN_MAX_PALETTE_COLORS];
    int n = 0;
    CHECK(conv_palette_load("/tmp/pal_test_raw8.pal", pal,
                        ZXN_MAX_PALETTE_COLORS, &n) == 0, "raw8 load");
    CHECK(n == 4, "raw8 count");
    CHECK(rgb_eq(pal[0], (rgba_t){.p = {0, 0, 0, 255}}), "raw8 color 0");
    CHECK(rgb_eq(pal[1], (rgba_t){.p = {255, 0, 0, 255}}), "raw8 color 1");
    CHECK(rgb_eq(pal[2], (rgba_t){.p = {0, 0, 255, 255}}), "raw8 color 2");
    CHECK(rgb_eq(pal[3], (rgba_t){.p = {255, 255, 255, 255}}), "raw8 color 3");
}

static void test_raw9_format(void) {
    rgba_t want[3] = {{.p = {0, 0, 0, 255}}, {.p = {255, 0, 255, 255}}, {.p = {0, 255, 255, 255}}};
    uint8_t raw[6];
    for (int i = 0; i < 3; i++)
        zxn_rgb_to_9bit_bytes(want[i], &raw[2 * i], &raw[2 * i + 1]);
    write_file("/tmp/pal_test_raw9.pal", raw, sizeof(raw));
    rgba_t pal[ZXN_MAX_PALETTE_COLORS];
    int n = 0;
    CHECK(conv_palette_load("/tmp/pal_test_raw9.pal", pal,
                        ZXN_MAX_PALETTE_COLORS, &n) == 0, "raw9 load");
    CHECK(n == 3, "raw9 count");
    for (int i = 0; i < 3; i++)
        CHECK(rgb_eq(pal[i], want[i]), "raw9 color");
}

static void test_rgba_format(void) {
    uint8_t raw[16] = {
        10, 20, 30, 0xFF,
        40, 50, 60, 0xFF,
        70, 80, 90, 0xFF,
        100, 110, 120, 0xFF
    };
    write_file("/tmp/pal_test_rgba.pal", raw, sizeof(raw));
    rgba_t pal[ZXN_MAX_PALETTE_COLORS];
    int n = 0;
    CHECK(conv_palette_load("/tmp/pal_test_rgba.pal", pal,
                        ZXN_MAX_PALETTE_COLORS, &n) == 0, "rgba load");
    CHECK(n == 4, "rgba count");
    CHECK(rgb_eq(pal[0], (rgba_t){.p = {10, 20, 30, 255}}), "rgba color 0");
    CHECK(rgb_eq(pal[1], (rgba_t){.p = {40, 50, 60, 255}}), "rgba color 1");
    CHECK(rgb_eq(pal[2], (rgba_t){.p = {70, 80, 90, 255}}), "rgba color 2");
    CHECK(rgb_eq(pal[3], (rgba_t){.p = {100, 110, 120, 255}}), "rgba color 3");
}

static void test_bad_files(void) {
    rgba_t pal[ZXN_MAX_PALETTE_COLORS];
    int n = 0;
    CHECK(conv_palette_load("/tmp/pal_test_missing.pal", pal,
                        ZXN_MAX_PALETTE_COLORS, &n) != 0, "missing file");
    write_file("/tmp/pal_test_empty.pal", "", 0);
    CHECK(conv_palette_load("/tmp/pal_test_empty.pal", pal,
                        ZXN_MAX_PALETTE_COLORS, &n) != 0, "empty file");
    uint8_t big[ZXN_MAX_PALETTE_COLORS * 4 + 1];
    memset(big, 0, sizeof(big));
    write_file("/tmp/pal_test_big.pal", big, sizeof(big));
    CHECK(conv_palette_load("/tmp/pal_test_big.pal", pal,
                        ZXN_MAX_PALETTE_COLORS, &n) != 0, "oversized file");
    const char *bad_text = "not a palette\n";
    write_file("/tmp/pal_test_bad.pal", bad_text, strlen(bad_text));
    CHECK(conv_palette_load("/tmp/pal_test_bad.pal", pal,
                        ZXN_MAX_PALETTE_COLORS, &n) != 0, "bad text file");
}

int main(void) {
    test_text_format();
    test_raw8_format();
    test_raw9_format();
    test_rgba_format();
    test_bad_files();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

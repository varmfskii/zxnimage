#include "../zxntools.h"
#include "../../libretroimage/src/legacy_pam.h"
#include <math.h>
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

static void write_bytes(const char *path, const void *data, size_t len)
{
    FILE *fp = fopen(path, "wb");
    if (!fp) { failures++; return; }
    fwrite(data, 1, len, fp);
    fclose(fp);
}

static void test_palette_and_types(void)
{
    pal_t p = palette(8);
    CHECK(p.l == 256 && p.dat != NULL, "palette(8) size");
    CHECK(p.dat[0xE0].p[R] == 255 && p.dat[0xE0].p[G] == 0 &&
          p.dat[0xE0].p[B] == 0 && p.dat[0xE0].p[A] == 255, "palette(8) red");
    free_pal(p);
    p = palette(4);
    CHECK(p.l == 16 && p.dat[1].p[B] == 182 && p.dat[2].p[R] == 182,
          "palette(4) colours");
    CHECK(p.dat[0].p[A] == 255 && p.dat[15].p[R] == 255, "palette(4) alpha");
    free_pal(p);
    p = palette(2);
    CHECK(p.l == 4 && p.dat[1].p[R] == 255 && p.dat[2].p[G] == 255,
          "palette(2)");
    free_pal(p);
    p = palette(1);
    CHECK(p.l == 2 && p.dat[1].p[R] == 255, "palette(1)");
    free_pal(p);

    rgba_t a = {0}, b = {0};
    a.p[R] = 255; b.p[B] = 255;
    CHECK(col_dist(a, b) == 2 * 255 * 255, "col_dist");
    CHECK(col_distg(128, (rgba_t){.p = {0}}) == (900 + 3481 + 121) * 128 * 128,
          "col_distg weights");
}

static void test_allocation_and_dither(void)
{
    pal_t p = new_pal(4);
    CHECK(p.l == 4 && p.dat != NULL, "new_pal");
    p.dat[0] = (rgba_t){.p = {0, 0, 0, 255}};
    p.dat[1] = (rgba_t){.p = {0, 0, 182, 255}};
    p.dat[2] = (rgba_t){.p = {182, 0, 0, 255}};
    p.dat[3] = (rgba_t){.p = {255, 255, 255, 255}};
    CHECK(palix((rgba_t){.p = {182, 0, 0, 255}}, p) == 2, "palix red");
    CHECK(palixg(255, p) == 3, "palixg white");

    rgb_t rgb = new_rgb(2, 1, 0);
    CHECK(rgb.x == 2 && rgb.y == 1 && rgb.dat != NULL, "new_rgb");
    rgb.dat[0][0] = (rgba_t){.p = {255, 0, 0, 255}};
    rgb.dat[0][1] = (rgba_t){.p = {0, 0, 182, 255}};
    ixed_t ixed = rgb2index(rgb, p);
    CHECK(ixed.x == 2 && ixed.y == 1 && ixed.dat[0][0] == 2 &&
          ixed.dat[0][1] == 1, "rgb2index rgb");
    free_ixed(ixed);

    rgb_t gray = new_rgb(2, 1, 1);
    gray.gdat[0][0] = 0;
    gray.gdat[0][1] = 255;
    ixed = rgb2index(gray, p);
    CHECK(ixed.dat[0][0] == 0 && ixed.dat[0][1] == 3, "rgb2index gray");
    free_ixed(ixed);
    free_rgb(gray);

    rgb_t dec = decimate(rgb, 1, 0, 1, 1);
    CHECK(dec.x == 1 && dec.y == 1 && dec.dat[0][0].p[B] == 182,
          "decimate");
    free_rgb(dec);
    free_rgb(rgb);
    free_pal(p);

    bm_t bm = new_bm(10, 2);
    CHECK(bm.x == 10 && bm.y == 2 && bm.dat != NULL, "new_bm");
    free_bm(bm);
}

static void test_io_formats(void)
{
    pal_t p = palette(8);
    FILE *fp = tmpfile();
    CHECK(fp != NULL, "tmpfile");
    if (fp) {
        writepal(p, fp);
        rewind(fp);
        pal_t q = readpal(256, fp);
        CHECK(q.l == 256 && memcmp(q.dat, p.dat, 256 * sizeof(rgba_t)) == 0,
              "writepal/readpal");
        free_pal(q);
        rewind(fp);
        nextpal(p, fp);
        rewind(fp);
        CHECK(getc(fp) == 0 && getc(fp) == 0, "nextpal black");
        fseek(fp, 2 * 0xE0, SEEK_SET);
        CHECK(getc(fp) == 0xE0 && getc(fp) == 0, "nextpal red");
        fclose(fp);
    }
    free_pal(p);

    fp = tmpfile();
    if (fp) {
        pal_t one = new_pal(1);
        one.dat[0] = (rgba_t){.p = {1, 2, 3, 255}};
        showpal(one, fp);
        free_pal(one);
        CHECK(ftell(fp) > 0, "showpal");
        fclose(fp);
    }

    fp = tmpfile();
    if (fp) {
        pal_t good = palette(2);
        writepal(good, fp);
        rewind(fp);
        pal_t shortpal = readpal(5, fp);
        CHECK(shortpal.l == 0 && shortpal.dat == NULL, "readpal short file");
        free_pal(shortpal);
        free_pal(good);
        fclose(fp);
    }

    uint8_t hdr[128];
    memset(hdr, 0, sizeof(hdr));
    memcpy(hdr, "PLUS3DOS\032", 9);
    hdr[11] = 0x34;
    hdr[12] = 0x12;
    uint8_t sum = 0;
    for (int i = 0; i < 127; i++)
        sum += hdr[i];
    hdr[127] = sum;
    CHECK(plus3dos(hdr) == 0x1234, "plus3dos valid");
    hdr[127] ^= 1;
    CHECK(plus3dos(hdr) == 0, "plus3dos bad checksum");
}

static void test_pam_readers(void)
{
    const uint8_t ppm[] = {255, 0, 0, 0, 0, 182};
    size_t hlen = 0;
    FILE *fp = fopen("/tmp/zxn_legacy_test.ppm", "wb");
    CHECK(fp != NULL, "ppm create");
    if (fp) {
        hlen = (size_t)fprintf(fp, "P6\n2 1\n255\n");
        fwrite(ppm, 1, sizeof(ppm), fp);
        fclose(fp);
    }
    fp = fopen("/tmp/zxn_legacy_test.ppm", "rb");
    if (fp) {
        fseek(fp, (long)hlen, SEEK_SET);
        struct pam pam;
        memset(&pam, 0, sizeof(pam));
        pam.file = fp;
        pam.width = 2;
        pam.height = 1;
        pam.depth = 3;
        pam.maxval = 255;
        pam.format = RPPM_FORMAT;
        pam.plainformat = 0;
        pam.bytes_per_sample = 1;
        rgb_t rgb = readrgb(&pam);
        CHECK(rgb.x == 2 && rgb.y == 1 && !rgb.gray, "readrgb ppm shape");
        CHECK(rgb.dat && rgb.dat[0][0].p[R] == 255 &&
              rgb.dat[0][1].p[B] == 182 && rgb.dat[0][1].p[A] == 255,
              "readrgb ppm pixels");
        free_rgb(rgb);
        fclose(fp);
    }

    uint8_t pgm[] = {'P','5','\n','2',' ','1','\n','2','5','5','\n', 0, 255};
    write_bytes("/tmp/zxn_legacy_test.pgm", pgm, sizeof(pgm));
    fp = fopen("/tmp/zxn_legacy_test.pgm", "rb");
    if (fp) {
        fseek(fp, 11, SEEK_SET);
        struct pam pam;
        memset(&pam, 0, sizeof(pam));
        pam.file = fp;
        pam.width = 2;
        pam.height = 1;
        pam.depth = 1;
        pam.maxval = 255;
        pam.format = RPGM_FORMAT;
        pam.plainformat = 0;
        pam.bytes_per_sample = 1;
        rgb_t rgb = readrgb(&pam);
        CHECK(rgb.gray && rgb.gdat && rgb.gdat[0][0] == 0 &&
              rgb.gdat[0][1] == 255, "readrgb pgm pixels");
        free_rgb(rgb);
        fclose(fp);
    }

    uint8_t pbm[] = {'P','4','\n','1','0',' ','1','\n', 0xA0, 0x80};
    write_bytes("/tmp/zxn_legacy_test.pbm", pbm, sizeof(pbm));
    fp = fopen("/tmp/zxn_legacy_test.pbm", "rb");
    if (fp) {
        fseek(fp, 8, SEEK_SET);
        struct pam pam;
        memset(&pam, 0, sizeof(pam));
        pam.file = fp;
        pam.width = 10;
        pam.height = 1;
        pam.depth = 1;
        pam.maxval = 1;
        pam.format = RPBM_FORMAT;
        pam.plainformat = 0;
        pam.bytes_per_sample = 1;
        bm_t bm = readbm(&pam);
        CHECK(bm.x == 10 && bm.y == 1 && bm.dat[0][0] == 0xA0 &&
              bm.dat[0][1] == 0x80, "readbm pbm pixels");
        free_bm(bm);
        fclose(fp);
    }

    fp = fopen("/tmp/zxn_legacy_test.ppm", "rb");
    if (fp) {
        fseek(fp, 11, SEEK_SET);
        struct pam pam;
        memset(&pam, 0, sizeof(pam));
        pam.file = fp;
        pam.width = 2;
        pam.height = 1;
        pam.depth = 3;
        pam.maxval = 255;
        pam.format = RPPM_FORMAT;
        pam.plainformat = 0;
        pam.bytes_per_sample = 1;
        pal_t p = palette(4);
        ixed_t ixed = readixed(&pam, p);
        CHECK(ixed.x == 2 && ixed.y == 1 && ixed.dat[0][0] == 10 &&
              ixed.dat[0][1] == 1, "readixed ppm");
        free_ixed(ixed);
        free_pal(p);
        fclose(fp);
    }

    uint8_t p3[] = "P3\n2 1\n255\n255 0 0 0 0 182\n";
    write_bytes("/tmp/zxn_legacy_test_p3.ppm", p3, sizeof(p3) - 1);
    fp = fopen("/tmp/zxn_legacy_test_p3.ppm", "rb");
    if (fp) {
        fseek(fp, 11, SEEK_SET);
        struct pam pam;
        memset(&pam, 0, sizeof(pam));
        pam.file = fp;
        pam.width = 2;
        pam.height = 1;
        pam.depth = 3;
        pam.maxval = 255;
        pam.format = PPM_FORMAT;
        pam.plainformat = 1;
        pam.bytes_per_sample = 1;
        rgb_t rgb = readrgb(&pam);
        CHECK(rgb.dat && rgb.dat[0][0].p[R] == 255 &&
              rgb.dat[0][1].p[B] == 182, "readrgb plain ppm");
        free_rgb(rgb);
        fclose(fp);
    }
}

static void test_writers_and_packing(void)
{
    pal_t p = palette(4);
    ixed_t ixed = new_ixed(4, 2, p.l);
    memcpy(ixed.pal.dat, p.dat, (size_t)p.l * sizeof(rgba_t));
    ixed.dat[0][0] = 0; ixed.dat[0][1] = 1; ixed.dat[0][2] = 2; ixed.dat[0][3] = 3;
    ixed.dat[1][0] = 0; ixed.dat[1][1] = 0; ixed.dat[1][2] = 0; ixed.dat[1][3] = 0;

    FILE *fp = tmpfile();
    if (fp) {
        writezxn(ixed, 4, 2, 4, 0, fp);
        rewind(fp);
        CHECK(getc(fp) == 0x01 && getc(fp) == 0x23, "writezxn depth4");
        fclose(fp);
    }
    fp = tmpfile();
    if (fp) {
        writeixed(ixed, 0, fp);
        rewind(fp);
        CHECK(getc(fp) == 'P' && getc(fp) == '6', "writeixed color header");
        fclose(fp);
    }
    fp = tmpfile();
    if (fp) {
        bm_t bm = new_bm(10, 1);
        memset(bm.dat[0], 0x80, 2);
        writebm(bm, fp);
        rewind(fp);
        CHECK(getc(fp) == 'P' && getc(fp) == '4', "writebm header");
        free_bm(bm);
        fclose(fp);
    }
    free_ixed(ixed);
    free_pal(p);
    CHECK(libzxntoolsver(0) == ZXNV, "libzxntoolsver value");
    const retro_version_t *ver = zxn_version_info();
    CHECK(ver == &zxn_image_version, "zxn version data pointer");
    CHECK(ver->code == ZXNIMAGE_VERSION && ver->code == ZXNV &&
          ver->major == 3 && ver->minor == 0 && ver->patch == 0,
          "zxn version data values");
    CHECK(strcmp(ver->name, "libzxnimage") == 0 &&
          strcmp(ver->string, ZXNIMAGE_VERSION_STRING) == 0 &&
          strcmp(ver->date, ZXND) == 0, "zxn version data strings");
    CHECK(libzxnimagever(0) == (int)ZXNIMAGE_VERSION,
          "libzxnimagever value");
}

int main(void)
{
    test_palette_and_types();
    test_allocation_and_dither();
    test_io_formats();
    test_pam_readers();
    test_writers_and_packing();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

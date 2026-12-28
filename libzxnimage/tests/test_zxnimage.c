#include "../zxnimage.h"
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

static int rgb_eq(rgba_t a, rgba_t b)
{
    return a.p[R] == b.p[R] && a.p[G] == b.p[G] && a.p[B] == b.p[B];
}

static int valid_grid_color(rgba_t c, int bits)
{
    rgba_t q = bits == 9 ? zxn_quantize_9bit(c) : zxn_quantize_8bit(c);
    if (bits == 9)
        return rgb_eq(c, q);
    /* for 8-bit, blue must be one of the 8-bit levels */
    return c.p[R] == q.p[R] && c.p[G] == q.p[G] &&
           (c.p[B] == 0 || c.p[B] == 73 || c.p[B] == 182 || c.p[B] == 255);
}

static rgb_t make_flat(int w, int h, int v)
{
    rgb_t img = zxn_image_alloc(w, h);
    for (int i = 0; i < w * h; i++)
        img.dat[0][i] = (rgba_t){.p = {(uint8_t)v, (uint8_t)v, (uint8_t)v, 255}};
    return img;
}

static rgb_t make_picture(int w, int h, int seed)
{
    rgb_t img = zxn_image_alloc(w, h);
    unsigned s = (unsigned)seed * 2654435761u + 1u;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            double fx = (double)x / (double)w;
            double fy = (double)y / (double)h;
            double fz = (sin((double)x / 20.0 + (double)y / 30.0) + 1.0) / 2.0;
            rgba_t c;
            c.p[R] = (uint8_t)(fx * 255.0);
            c.p[G] = (uint8_t)(fy * 255.0);
            c.p[B] = (uint8_t)(fz * 255.0);
            c.p[A] = 255;
            if (y >= 30 && y < 100 && x >= 20 && x < 110) c = (rgba_t){.p = {230, 51, 38, 255}};
            if (y >= 60 && y < 150 && x >= 150 && x < 230) c = (rgba_t){.p = {26, 115, 217, 255}};
            s = s * 1664525u + 1013904223u;
            int n = (int)((s >> 24) & 0xFF) - 128;
            n /= 12;
            c.p[R] = (uint8_t)(c.p[R] + n < 0 ? 0 : (c.p[R] + n > 255 ? 255 : c.p[R] + n));
            c.p[G] = (uint8_t)(c.p[G] + n < 0 ? 0 : (c.p[G] + n > 255 ? 255 : c.p[G] + n));
            c.p[B] = (uint8_t)(c.p[B] + n < 0 ? 0 : (c.p[B] + n > 255 ? 255 : c.p[B] + n));
            img.dat[0][(size_t)y * (size_t)w + (size_t)x] = c;
        }
    }
    return img;
}

static void test_color_and_names(void)
{
    rgba_t c;
    c = zxn_quantize_9bit((rgba_t){.p = {128, 128, 128, 255}});
    CHECK(c.p[R] == 146 && c.p[G] == 146 && c.p[B] == 146, "quantize 9-bit");
    c = zxn_quantize_8bit((rgba_t){.p = {255, 255, 255, 255}});
    CHECK(c.p[R] == 255 && c.p[G] == 255 && c.p[B] == 255, "quantize 8-bit white");
    CHECK(zxn_rgb_to_8bit_byte((rgba_t){.p = {255, 0, 0, 255}}) == 0xE0, "8-bit red byte");
    CHECK(zxn_rgb_to_8bit_byte((rgba_t){.p = {255, 255, 255, 255}}) == 0xFF, "8-bit white byte");
    CHECK(zxn_rgb_to_ulaplus_byte((rgba_t){.p = {255, 0, 0, 255}}) == 0x1C, "ulaplus red byte");
    uint8_t b0, b1;
    zxn_rgb_to_9bit_bytes((rgba_t){.p = {255, 0, 255, 255}}, &b0, &b1);
    c = zxn_9bit_bytes_to_rgb(b0, b1);
    CHECK(c.p[R] == 255 && c.p[G] == 0 && c.p[B] == 255, "9-bit bytes roundtrip");
    c = zxn_8bit_byte_to_rgb(0xFF);
    CHECK(c.p[R] == 255 && c.p[G] == 255 && c.p[B] == 255, "8-bit byte decode");
    CHECK(zxn_luma((rgba_t){.p = {255, 255, 255, 255}}) > zxn_luma((rgba_t){.p = {0, 0, 0, 255}}), "luma order");

    uint8_t mask = 0;
    CHECK(zxn_resolve_ulanext_mask(1, -1, &mask) == 0 && mask == 0x01, "mask ink 1");
    CHECK(zxn_resolve_ulanext_mask(3, -1, &mask) == 0 && mask == 0x03, "mask ink 3");
    CHECK(zxn_resolve_ulanext_mask(200, -1, &mask) == 0 && mask == 0xFF, "mask ink 200");
    CHECK(zxn_resolve_ulanext_mask(-1, 1, &mask) == 0 && mask == 0xFF, "mask paper 1");
    CHECK(zxn_resolve_ulanext_mask(-1, 5, &mask) == 0 && mask == 0x1F, "mask paper 5");
    CHECK(zxn_resolve_ulanext_mask(-1, -1, &mask) == 0 && mask == 0x0F, "mask default");
    CHECK(zxn_resolve_ulanext_mask(4, 4, &mask) != 0, "mask both rejected");
    CHECK(zxn_resolve_ulanext_mask(300, -1, &mask) != 0, "mask too large rejected");
    int ni, np;
    CHECK(zxn_ulanext_tier(0x0F, &ni, &np) == 0 && ni == 16 && np == 16, "tier 0F");
    CHECK(zxn_ulanext_tier(0xFF, &ni, &np) == 0 && ni == 256 && np == 1, "tier FF");
    CHECK(zxn_ulanext_tier(0x02, &ni, &np) != 0, "bad tier rejected");

    CHECK(strcmp(zxn_dither_canonical("FS"), "floyd-steinberg") == 0, "alias FS");
    CHECK(strcmp(zxn_dither_canonical("JJN"), "jarvis") == 0, "alias JJN");
    CHECK(strcmp(zxn_dither_canonical("b"), "bayer") == 0, "alias b");
    CHECK(strcmp(zxn_dither_canonical("bayer8"), "bayer8") == 0, "bayer8");
    CHECK(zxn_dither_canonical("ordered") == NULL, "unknown dither rejected");
    CHECK(zxn_dither_classify("bayer") == 1 && zxn_dither_classify("bayer16") == 1, "classify two-color");
    CHECK(zxn_dither_classify("floyd-steinberg") == 2 && zxn_dither_classify("riemersma") == 2,
          "classify multicolor");
    CHECK(zxn_dither_classify("none") == 0, "classify none");
    CHECK(zxn_dither_is_legacy("atkinson") && !zxn_dither_is_legacy("jarvis"), "legacy check");

    rgba_t pal16[16];
    zxn_classic_16_palette(pal16, (rgba_t){.p = {42, 42, 42, 255}});
    CHECK(pal16[2].p[R] == 215 && pal16[10].p[R] == 255 && pal16[8].p[G] == 42, "classic 16 palette");
}

static void test_palette_builders(void)
{
    rgb_t img = make_picture(256, 192, 3);
    rgba_t pal[ZXN_MAX_PALETTE_COLORS];
    int n = 0;

    CHECK(zxn_build_indexed_palette(&img, 16, pal, &n) == 0 && n == 16, "indexed 16");
    for (int i = 0; i < n; i++) CHECK(valid_grid_color(pal[i], 9), "indexed grid 9");
    CHECK(zxn_build_nodither_palette(&img, 16, pal, &n) == 0 && n == 16, "nodither 16");
    for (int i = 0; i < n; i++) CHECK(valid_grid_color(pal[i], 9), "nodither grid 9");
    CHECK(zxn_build_corner_mediancut_palette(&img, 16, pal, &n) == 0 && n == 16, "corner 16");
    for (int i = 0; i < n; i++) CHECK(valid_grid_color(pal[i], 9), "corner grid 9");

    zxn_palette_options_t opt;
    zxn_palette_options_default(&opt);
    opt.size = 16;
    CHECK(strcmp(zxn_palette_resolve_method(&opt), "kmeans") == 0, "auto bayer -> kmeans");
    opt.dither = "atkinson";
    CHECK(strcmp(zxn_palette_resolve_method(&opt), "cube") == 0, "auto atkinson -> cube");
    opt.dither = "bluenoise";
    CHECK(strcmp(zxn_palette_resolve_method(&opt), "kmeans") == 0, "auto bluenoise -> kmeans");
    opt.dither = "jarvis";
    CHECK(strcmp(zxn_palette_resolve_method(&opt), "cube") == 0, "auto jarvis -> cube");
    opt.dither = "bayer";
    opt.bits = 8;
    opt.size = 256;
    CHECK(strcmp(zxn_palette_resolve_method(&opt), "grid") == 0, "auto 8bit 256 -> grid");
    opt.bits = 9;
    CHECK(strcmp(zxn_palette_resolve_method(&opt), "kmeans") == 0, "auto 9bit 256 -> kmeans");
    opt.dither = "atkinson";
    CHECK(strcmp(zxn_palette_resolve_method(&opt), "cube") == 0, "auto 9bit atkinson -> cube");
    opt.bits = 7;
    CHECK(zxn_palette_resolve_method(&opt) == NULL, "bad bits rejected");
    opt.bits = 9; opt.size = 1;
    CHECK(zxn_palette_resolve_method(&opt) == NULL, "size 1 rejected");
    opt.size = 16; opt.method = ZXN_METHOD_PAIR;
    CHECK(zxn_palette_resolve_method(&opt) == NULL, "pair on simple rejected");
    opt.method = ZXN_METHOD_AUTO; opt.ulanext_mask = 0x0F;
    CHECK(strcmp(zxn_palette_resolve_method(&opt), "pair") == 0, "auto banks -> pair");
    opt.method = ZXN_METHOD_PAPER;
    CHECK(zxn_palette_resolve_method(&opt) == NULL, "paper non-FF rejected");
    opt.method = ZXN_METHOD_AUTO; opt.mode = "shr";
    CHECK(zxn_palette_resolve_method(&opt) == NULL, "bad bank mode rejected");
    opt.mode = "scr"; opt.ulanext_mask = 0xFF;
    CHECK(strcmp(zxn_palette_resolve_method(&opt), "paper") == 0, "auto FF -> paper");
    opt.ulanext_mask = 0x10F;
    CHECK(zxn_palette_resolve_method(&opt) == NULL, "mask out of range rejected");
    opt.ulanext_mask = 0;
    opt.beta = NAN;
    CHECK(zxn_palette_resolve_method(&opt) == NULL, "NaN beta rejected");
    opt.beta = 0.25;
    opt.weight_power = NAN;
    CHECK(zxn_palette_resolve_method(&opt) == NULL, "NaN weight_power rejected");
    opt.weight_power = 0.0;

    zxn_palette_result_t res;
    zxn_palette_options_default(&opt);
    opt.size = 16; opt.method = ZXN_METHOD_AUTO; opt.dither = "bayer";
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0, "choose kmeans");
    CHECK(strcmp(res.method, "kmeans") == 0 && res.palette.l == 16, "kmeans result");
    for (int i = 0; i < res.palette.l; i++) CHECK(valid_grid_color(res.palette.dat[i], 9), "kmeans valid");
    rgba_t first[16];
    memcpy(first, res.palette.dat, sizeof(first));
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0, "choose kmeans again");
    CHECK(memcmp(first, res.palette.dat, sizeof(first)) == 0, "kmeans deterministic");
    zxn_palette_result_free(&res);

    opt.bits = 8; opt.size = 16;
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0 && res.palette.l == 16, "kmeans 8bit");
    for (int i = 0; i < res.palette.l; i++) CHECK(valid_grid_color(res.palette.dat[i], 8), "kmeans 8bit valid");
    zxn_palette_result_free(&res);

    opt.method = ZXN_METHOD_CUBE; opt.dither = "atkinson"; opt.seed = 1;
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0 && res.palette.l == 16, "cube 16");
    for (int i = 0; i < res.palette.l; i++) CHECK(valid_grid_color(res.palette.dat[i], 8), "cube valid");
    zxn_palette_result_free(&res);

    opt.method = ZXN_METHOD_AUTO; opt.bits = 8; opt.size = 256; opt.dither = "bayer";
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0, "grid choose");
    CHECK(strcmp(res.method, "grid") == 0 && res.palette.l == 256, "grid result");
    CHECK(valid_grid_color(res.palette.dat[0], 8) && valid_grid_color(res.palette.dat[255], 8), "grid valid");
    int uniq = 0;
    for (int i = 0; i < 256; i++) {
        int dup = 0;
        for (int j = 0; j < i; j++) if (rgb_eq(res.palette.dat[i], res.palette.dat[j])) dup = 1;
        if (!dup) uniq++;
    }
    CHECK(uniq == 256, "grid has 256 unique");
    zxn_palette_result_free(&res);

    zxn_image_free(&img);
}

static void test_palette_legacy_and_flat(void)
{
    rgb_t img = make_picture(256, 192, 3);
    zxn_palette_options_t opt;
    zxn_palette_options_default(&opt);
    opt.method = ZXN_METHOD_LEGACY;
    opt.dither = "none";
    opt.size = 16;
    zxn_palette_result_t res;
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0, "legacy none choose");
    CHECK(strcmp(res.method, "legacy") == 0 && res.palette.l == 16, "legacy method result");
    for (int i = 0; i < 16; i++) CHECK(valid_grid_color(res.palette.dat[i], 9), "legacy 9bit valid");
    zxn_palette_result_free(&res);
    opt.dither = "bayer"; opt.bits = 8;
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0 && res.palette.l == 16, "legacy bayer 8bit");
    for (int i = 0; i < 16; i++) CHECK(valid_grid_color(res.palette.dat[i], 8), "legacy 8bit valid");
    zxn_palette_result_free(&res);

    rgb_t flat = make_flat(64, 64, 200);
    zxn_palette_options_default(&opt);
    opt.method = ZXN_METHOD_KMEANS;
    opt.size = 16;
    CHECK(zxn_choose_palette(&flat, &opt, &res) == 0, "flat kmeans");
    CHECK(res.palette.l == 16 && res.note[0] != '\0', "flat palette padded with note");
    zxn_palette_result_free(&res);
    zxn_image_free(&flat);
    zxn_image_free(&img);
}

static void test_banks(void)
{
    rgb_t img = make_picture(256, 192, 7);
    zxn_palette_options_t opt;
    zxn_palette_options_default(&opt);
    opt.ulanext_mask = 0x0F;
    zxn_palette_result_t res;
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0, "banks 0F pair");
    CHECK(strcmp(res.method, "pair") == 0, "pair method");
    CHECK(res.ink_bank.l == 16 && res.paper_bank.l == 16, "banks sizes");
    CHECK(res.attributes != NULL && res.attr_rows == 24 && res.attr_cols == 32, "bank attrs shape");
    for (int i = 0; i < res.ink_bank.l; i++) CHECK(valid_grid_color(res.ink_bank.dat[i], 9), "ink valid");
    for (int i = 0; i < res.paper_bank.l; i++) CHECK(valid_grid_color(res.paper_bank.dat[i], 9), "paper valid");
    for (int i = 0; i < 24 * 32; i++) {
        uint8_t a = res.attributes[i];
        if ((a & 0x0F) >= 16 || (a >> 4) >= 16) { CHECK(0, "bank attr range"); break; }
    }
    rgba_t ink0[16], pap0[16];
    uint8_t attr0[24 * 32];
    memcpy(ink0, res.ink_bank.dat, sizeof(ink0));
    memcpy(pap0, res.paper_bank.dat, sizeof(pap0));
    memcpy(attr0, res.attributes, sizeof(attr0));
    zxn_palette_result_free(&res);
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0, "banks pair again");
    CHECK(memcmp(ink0, res.ink_bank.dat, sizeof(ink0)) == 0 &&
          memcmp(pap0, res.paper_bank.dat, sizeof(pap0)) == 0 &&
          memcmp(attr0, res.attributes, sizeof(attr0)) == 0, "banks pair deterministic");
    zxn_palette_result_free(&res);

    opt.mode = "mlt";
    opt.assign = 0;
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0, "banks mlt no assign");
    CHECK(res.attributes == NULL && res.attr_rows == 0 && res.ink_bank.l == 16 && res.paper_bank.l == 16,
          "bank no assign");
    zxn_palette_result_free(&res);

    /* legacy banks */
    zxn_palette_options_default(&opt);
    opt.ulanext_mask = 0x07;
    opt.method = ZXN_METHOD_LEGACY;
    opt.assign = 0;
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0, "legacy banks 07");
    CHECK(strcmp(res.method, "legacy") == 0 && res.ink_bank.l == 8 && res.paper_bank.l == 32, "legacy bank sizes");
    for (int i = 0; i < res.ink_bank.l; i++) CHECK(valid_grid_color(res.ink_bank.dat[i], 9), "legacy ink valid");
    for (int i = 0; i < res.paper_bank.l; i++) CHECK(valid_grid_color(res.paper_bank.dat[i], 9), "legacy paper valid");
    zxn_palette_result_free(&res);

    /* FF tier, shortlist for speed */
    zxn_palette_options_default(&opt);
    opt.ulanext_mask = 0xFF;
    opt.bits = 8;
    opt.exhaustive_paper = 0;
    opt.paper_shortlist = 6;
    opt.assign = 0;
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0, "FF bits8 paper shortlist");
    CHECK(strcmp(res.method, "paper") == 0 && res.ink_bank.l == 256 && res.paper_bank.l == 1, "FF sizes");
    CHECK(valid_grid_color(res.paper_bank.dat[0], 8), "FF paper 8bit valid");
    int u = 0;
    for (int i = 0; i < 256; i++) {
        int dup = 0;
        for (int j = 0; j < i; j++) if (rgb_eq(res.ink_bank.dat[i], res.ink_bank.dat[j])) dup = 1;
        if (!dup) u++;
    }
    CHECK(u == 256, "FF 8bit inks cover grid");
    zxn_palette_result_free(&res);

    opt.bits = 9;
    opt.paper_shortlist = 4;
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0, "FF bits9 paper shortlist");
    CHECK(res.ink_bank.l == 256 && res.paper_bank.l == 1 && valid_grid_color(res.paper_bank.dat[0], 8),
          "FF 9bit paper 8-bit valid");
    for (int i = 0; i < 256; i++) CHECK(valid_grid_color(res.ink_bank.dat[i], 9), "FF 9bit ink valid");
    zxn_palette_result_free(&res);

    /* flat image has fewer colours than bank slots (e.g. 2 vs 128) */
    rgb_t flat = make_flat(256, 192, 90);
    zxn_palette_options_default(&opt);
    opt.ulanext_mask = 0x01;
    opt.method = ZXN_METHOD_PIXEL;
    CHECK(zxn_choose_palette(&flat, &opt, &res) == 0, "flat pixel banks 01");
    CHECK(res.ink_bank.l == 2 && res.paper_bank.l == 128 && res.attributes != NULL, "flat bank sizes");
    zxn_palette_result_free(&res);
    zxn_image_free(&flat);

    /* independent method cheap with iters=0 */
    zxn_palette_options_default(&opt);
    opt.ulanext_mask = 0x0F;
    opt.method = ZXN_METHOD_INDEPENDENT;
    opt.assign = 0;
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0, "independent banks");
    CHECK(res.ink_bank.l == 16 && res.paper_bank.l == 16, "independent sizes");
    zxn_palette_result_free(&res);

    zxn_image_free(&img);
}

static void test_attrs_and_shr(void)
{
    rgb_t img = make_picture(256, 192, 11);
    zxn_attr_ctx_t ctx;
    CHECK(zxn_attr_ctx_init(&ctx) == 0, "attr ctx init");
    uint8_t attrs[192 * 32];
    CHECK(zxn_choose_attributes(&img, &ctx, 0, attrs) == 24, "classic attrs scr rows");
    for (int i = 0; i < 24 * 32; i++) {
        if ((attrs[i] & 7) == ((attrs[i] >> 3) & 7)) { CHECK(0, "classic attr ink!=paper"); break; }
    }
    CHECK(zxn_choose_attributes(&img, &ctx, 1, attrs) == 192, "classic attrs 8x1 rows");
    uint8_t expanded[192 * 32];
    CHECK(zxn_expand_attributes_to_scanlines(attrs, 24, 0, expanded) == 0, "expand 24x32");
    CHECK(zxn_expand_attributes_to_scanlines(attrs, 192, 1, expanded) == 0, "expand 192x32");

    /* ULANext assigned attributes decode into banks */
    zxn_palette_options_t opt;
    zxn_palette_options_default(&opt);
    opt.ulanext_mask = 0x0F;
    zxn_palette_result_t res;
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0, "banks for attrs");
    zxn_attr_ctx_t uctx;
    zxn_attr_ctx_init(&uctx);
    uctx.ulanext = 1;
    uctx.mask = 0x0F;
    uctx.ink_bank = res.ink_bank;
    uctx.paper_bank = res.paper_bank;
    for (int i = 0; i < res.attr_rows * res.attr_cols; i++) {
        rgba_t ci, cp;
        zxn_decode_attribute_colors(res.attributes[i], &uctx, &ci, &cp);
        if (!(rgb_eq(ci, res.ink_bank.dat[res.attributes[i] & 0x0F]) ||
              rgb_eq(cp, res.paper_bank.dat[(res.attributes[i] >> 4) & 0x0F]))) {
            CHECK(0, "ulanext attr decodes into banks");
            break;
        }
    }
    zxn_palette_result_free(&res);
    zxn_attr_ctx_free(&uctx);

    /* SHR two-colour choice */
    rgb_t wide = make_picture(512, 192, 5);
    rgba_t paper, ink;
    uint8_t hattr = zxn_choose_shr_two_colors(&wide, &ctx, &paper, &ink);
    CHECK((hattr & 7) != ((hattr >> 3) & 7), "shr attr ink differs from paper");
    CHECK(!rgb_eq(paper, ink), "shr colours differ");
    zxn_attr_ctx_free(&ctx);
    zxn_image_free(&wide);
    zxn_image_free(&img);
}

static void test_dither_legacy_and_new(void)
{
    rgb_t img = make_picture(256, 192, 13);
    rgba_t pal[16];
    zxn_palette_options_t opt;
    zxn_palette_options_default(&opt);
    opt.size = 16;
    opt.method = ZXN_METHOD_LEGACY;
    opt.dither = "none";
    zxn_palette_result_t res;
    CHECK(zxn_choose_palette(&img, &opt, &res) == 0, "palette for dither");
    memcpy(pal, res.palette.dat, sizeof(pal));
    zxn_palette_result_free(&res);

    uint8_t *idx = malloc(256 * 192);
    rgb_t prev;
    CHECK(zxn_legacy_dither_indexed(&img, pal, 16, "none", 128.0, idx, &prev) == 0, "legacy indexed none");
    for (int i = 0; i < 256 * 192; i++) {
        if (idx[i] >= 16 || !rgb_eq(prev.dat[0][i], pal[idx[i]])) { CHECK(0, "legacy indexed map"); break; }
    }
    zxn_image_free(&prev);
    CHECK(zxn_legacy_dither_indexed(&img, pal, 16, "b", 128.0, idx, NULL) == 0, "legacy indexed bayer");
    CHECK(zxn_legacy_dither_indexed(&img, pal, 16, "fs", 128.0, idx, NULL) == 0, "legacy indexed fs");
    CHECK(zxn_legacy_dither_indexed(&img, pal, 16, "a", 128.0, idx, NULL) == 0, "legacy indexed atkinson");
    CHECK(zxn_legacy_dither_indexed(&img, pal, 16, "b", -1.0, idx, NULL) != 0,
          "legacy negative clamp rejected");
    CHECK(zxn_legacy_dither_indexed(&img, pal, 16, "b", NAN, idx, NULL) != 0,
          "legacy NaN clamp rejected");
    rgb_t badprev = {0};
    CHECK(zxn_legacy_dither_indexed(&img, pal, 16, "nope", 128.0, idx, &badprev) != 0 &&
          badprev.dat == NULL, "legacy bad mode keeps preview empty");

    uint8_t packed[256 / 2 * 192], nib[256 * 192];
    CHECK(zxn_legacy_dither_nibble(&img, pal, 16, "bayer", 128.0, packed, nib, &prev) == 0,
          "legacy nibble");
    for (int i = 0; i < 256 / 2 * 192; i++) {
        uint8_t b = packed[i];
        if ((b >> 4) >= 16 || (b & 15) >= 16) { CHECK(0, "legacy nibble range"); break; }
    }
    zxn_image_free(&prev);

    zxn_attr_ctx_t ctx;
    CHECK(zxn_attr_ctx_init(&ctx) == 0, "attr ctx init");
    uint8_t attrs[192 * 32], scan[192 * 32], bgrid[24 * 32 * 8], bgrid2[24 * 32 * 8];
    CHECK(zxn_choose_attributes(&img, &ctx, 0, attrs) == 24, "choose attrs");
    CHECK(zxn_expand_attributes_to_scanlines(attrs, 24, 0, scan) == 0, "expand attrs");
    CHECK(zxn_legacy_dither_ordered_bayer(&img, scan, &ctx, 1, bgrid, &prev) == 0,
          "legacy ordered bayer");
    CHECK(prev.x == 256 && prev.y == 192, "legacy ordered preview");
    zxn_image_free(&prev);
    CHECK(zxn_legacy_dither_ordered_bayer(&img, scan, &ctx, 0, bgrid2, NULL) == 0,
          "legacy ordered none");
    CHECK(zxn_legacy_dither_error_diffusion(&img, scan, &ctx, "fs", 128.0, bgrid2, &prev) == 0,
          "legacy error diffusion");
    zxn_image_free(&prev);

    rgb_t wide = make_picture(512, 192, 17);
    uint8_t shr_bits[12288];
    CHECK(zxn_legacy_dither_shr(&wide, pal[0], pal[15], "bayer", 128.0, shr_bits, &prev) == 0,
          "legacy shr");
    CHECK(prev.x == 512 && prev.y == 192, "legacy shr preview");
    zxn_image_free(&prev);
    zxn_image_free(&wide);

    /* new engine: every algorithm runs and is deterministic */
    static const char *algos[] = {
        "none", "bayer2", "bayer4", "bayer8", "bayer16", "halftone4", "bluenoise", "noise",
        "floyd-steinberg", "jarvis", "stucki", "burkes", "sierra", "sierra2",
        "sierra-lite", "atkinson", "riemersma"
    };
    rgb_t small = make_picture(64, 48, 21);
    zxn_dither_options_t dopt;
    uint8_t idx2[64 * 48];
    for (size_t a = 0; a < sizeof(algos) / sizeof(algos[0]); a++) {
        CHECK(zxn_dither_options_init(&dopt, algos[a]) == 0, "dither options init");
        if (strcmp(algos[a], "bayer") == 0)
            CHECK(strcmp(dopt.algorithm, "bayer8") == 0, "bayer normalized");
        CHECK(zxn_dither_palette(&small, pal, 16, &dopt, idx, &prev) == 0, algos[a]);
        CHECK(zxn_dither_palette(&small, pal, 16, &dopt, idx2, NULL) == 0, "dither again");
        if (memcmp(idx, idx2, 64 * 48) != 0) CHECK(0, "dither deterministic");
        for (int i = 0; i < 64 * 48; i++)
            if (idx[i] >= 16) { CHECK(0, "dither index range"); break; }
        zxn_image_free(&prev);
    }
    CHECK(zxn_dither_options_init(&dopt, "nope") != 0, "bad dither rejected");
    CHECK(zxn_dither_options_init(&dopt, "none") == 0, "none options");
    dopt.strength = 3.0;
    CHECK(zxn_dither_palette(&small, pal, 16, &dopt, idx, NULL) != 0, "bad strength rejected");
    CHECK(zxn_dither_options_init(&dopt, "bayer") == 0 &&
          strcmp(dopt.algorithm, "bayer8") == 0, "bayer alias becomes bayer8");
    dopt.error_clamp = NAN;
    CHECK(zxn_dither_palette(&small, pal, 16, &dopt, idx, NULL) != 0, "NaN clamp rejected");
    dopt.error_clamp = 0.3;
    strcpy(dopt.algorithm, "fs");
    CHECK(zxn_dither_palette(&small, pal, 16, &dopt, idx, NULL) != 0,
          "non-canonical option algorithm rejected");

    /* threshold maps */
    int bayer[64 * 64];
    CHECK(zxn_bayer_matrix(8, bayer) == 0, "bayer matrix 8");
    int seen[256] = {0};
    for (int i = 0; i < 64; i++) {
        if (bayer[i] < 0 || bayer[i] >= 64) { CHECK(0, "bayer range"); break; }
        seen[bayer[i]] = 1;
    }
    int ok = 1;
    for (int i = 0; i < 64; i++) if (!seen[i]) ok = 0;
    CHECK(ok, "bayer permutation");
    CHECK(zxn_bayer_matrix(6, bayer) != 0, "bayer non-pow2 rejected");
    int ht[16];
    zxn_halftone4_ranks(ht);
    memset(seen, 0, sizeof(seen));
    ok = 1;
    for (int i = 0; i < 16; i++) seen[ht[i]] = 1;
    for (int i = 0; i < 16; i++) if (!seen[i]) ok = 0;
    CHECK(ok, "halftone permutation");

    /* blue noise permutation and determinism (small n for speed) */
    int bn[16 * 16], bn2[16 * 16];
    CHECK(zxn_blue_noise_ranks(16, 1.5, 0, bn) == 0, "blue noise 16");
    CHECK(zxn_blue_noise_ranks(16, 1.5, 0, bn2) == 0, "blue noise again");
    CHECK(memcmp(bn, bn2, sizeof(bn)) == 0, "blue noise deterministic");
    memset(seen, 0, sizeof(seen));
    ok = 1;
    for (int i = 0; i < 256; i++) {
        if (bn[i] < 0 || bn[i] >= 256) { ok = 0; break; }
        seen[bn[i]] = 1;
    }
    for (int i = 0; i < 256 && ok; i++) if (!seen[i]) ok = 0;
    CHECK(ok, "blue noise permutation");

    /* tone tracking: flat mid-grey between black and white */
    rgba_t bw[2] = {{.p = {0, 0, 0, 255}}, {.p = {255, 255, 255, 255}}};
    const char *tone_algos[] = {"bayer8", "bluenoise", "floyd-steinberg", "atkinson", "riemersma", "noise"};
    for (size_t a = 0; a < sizeof(tone_algos) / sizeof(tone_algos[0]); a++) {
        rgb_t g = make_flat(64, 64, 188);
        CHECK(zxn_dither_options_init(&dopt, tone_algos[a]) == 0, "tone opts");
        CHECK(zxn_dither_palette(&g, bw, 2, &dopt, idx, NULL) == 0, "tone palette dither");
        double mean = 0.0;
        for (int i = 0; i < 64 * 64; i++) mean += idx[i];
        mean /= (64.0 * 64.0);
        CHECK(fabs(mean - 0.5) < 0.07, "palette tone tracking linear");
        zxn_image_free(&g);
    }
    {
        rgb_t g = make_flat(64, 64, 188);
        rgba_t ink_arr[64 * 64], paper_arr[64 * 64];
        for (int i = 0; i < 64 * 64; i++) { ink_arr[i] = bw[1]; paper_arr[i] = bw[0]; }
        zxn_dither_options_init(&dopt, "floyd-steinberg");
        uint8_t mask[64 * 64];
        CHECK(zxn_dither_pairs(&g, ink_arr, paper_arr, &dopt, mask, NULL) == 0, "pair dither");
        double mean = 0.0;
        for (int i = 0; i < 64 * 64; i++) mean += mask[i];
        mean /= (64.0 * 64.0);
        CHECK(fabs(mean - 0.5) < 0.05, "pair tone tracking");
        zxn_image_free(&g);
    }
    {
        rgb_t g = make_flat(64, 64, 128);
        zxn_dither_options_init(&dopt, "bayer8");
        dopt.linear = 1;
        CHECK(zxn_dither_palette(&g, bw, 2, &dopt, idx, NULL) == 0, "linear bayer");
        double lin = 0.0;
        for (int i = 0; i < 64 * 64; i++) lin += idx[i];
        lin /= (64.0 * 64.0);
        dopt.linear = 0;
        CHECK(zxn_dither_palette(&g, bw, 2, &dopt, idx, NULL) == 0, "gamma bayer");
        double gam = 0.0;
        for (int i = 0; i < 64 * 64; i++) gam += idx[i];
        gam /= (64.0 * 64.0);
        CHECK(lin < 0.30 && gam > 0.45, "gamma vs linear differ");
        zxn_image_free(&g);
    }

    /* adapters */
    zxn_dither_options_init(&dopt, "floyd-steinberg");
    uint8_t *packed2 = malloc(256 / 2 * 192);
    uint8_t *nib2 = malloc(256 * 192);
    CHECK(zxn_dither_indexed_8bit(&img, pal, 16, &dopt, idx, &prev) == 0, "new adapter indexed");
    zxn_image_free(&prev);
    CHECK(zxn_dither_nibble_packed(&img, pal, 16, &dopt, packed2, nib2, &prev) == 0, "new adapter nibble");
    for (int y = 0; y < 192; y++)
        for (int bx = 0; bx < 128; bx++) {
            uint8_t b = packed2[y * 128 + bx];
            if (b != (uint8_t)(((nib2[y * 256 + bx * 2] & 15) << 4) | (nib2[y * 256 + bx * 2 + 1] & 15))) {
                CHECK(0, "nibble pack matches grid");
                y = 192; break;
            }
        }
    zxn_image_free(&prev);
    free(packed2);
    free(nib2);
    wide = make_picture(512, 192, 23);
    uint8_t sbits[12288];
    CHECK(zxn_dither_shr_two_color(&wide, bw[0], bw[1], &dopt, sbits, &prev) == 0, "new adapter shr");
    CHECK(prev.dat[0][0].p[R] == 0 || prev.dat[0][0].p[R] == 255, "shr preview two colours");
    zxn_image_free(&prev);
    zxn_image_free(&wide);
    CHECK(zxn_choose_attributes(&img, &ctx, 0, attrs) == 24, "attrs for cells");
    CHECK(zxn_expand_attributes_to_scanlines(attrs, 24, 0, scan) == 0, "expand for cells");
    CHECK(zxn_dither_attribute_cells(&img, scan, &ctx, &dopt, bgrid, &prev) == 0,
          "new adapter attribute cells");
    CHECK(prev.x == 256 && prev.y == 192, "cells preview size");
    zxn_image_free(&prev);
    zxn_attr_ctx_free(&ctx);

    free(idx);
    zxn_image_free(&small);
    zxn_image_free(&img);
}

static void test_packing(void)
{
    uint8_t bitmap[24 * 32 * 8];
    uint8_t attr_rows[192 * 32];
    uint8_t attr24[24 * 32];
    for (int i = 0; i < 24 * 32 * 8; i++) bitmap[i] = (uint8_t)((i * 73) & 0xFF);
    for (int i = 0; i < 192 * 32; i++) attr_rows[i] = (uint8_t)(i & 0x7F);
    for (int i = 0; i < 24 * 32; i++) attr24[i] = (uint8_t)(i & 0x7F);

    uint8_t out[12288];
    CHECK(zxn_pack_zx_screen(bitmap, attr24, out) == 0, "pack scr");
    for (int y = 0; y < 192; y++) {
        int by = y / 8, dy = y % 8;
        for (int bx = 0; bx < 32; bx++) {
            int off = ((y & 0xC0) << 5) | ((y & 7) << 8) | ((y & 0x38) << 2) | bx;
            uint8_t cell_byte = bitmap[(by * 32 + bx) * 8 + dy];
            if (out[off] != cell_byte) { CHECK(0, "scr bitmap offset"); y = 192; break; }
            if (out[6144 + by * 32 + bx] != (attr24[by * 32 + bx] & 0x7F)) {
                CHECK(0, "scr attr offset"); y = 192; break;
            }
        }
    }
    CHECK(zxn_pack_shc_screen(bitmap, attr_rows, out) == 0, "pack shc");
    CHECK(zxn_pack_mlt_screen(bitmap, attr_rows, out) == 0, "pack mlt");
    CHECK(zxn_pack_mc_screen(bitmap, attr_rows, out) == 0, "pack mc");
    uint8_t mc[12288];
    CHECK(zxn_pack_mc_screen(bitmap, attr_rows, mc) == 0, "pack mc 2");
    for (int y = 0; y < 192; y++) {
        int by = y / 8, dy = y % 8;
        for (int bx = 0; bx < 32; bx++) {
            if (mc[y * 32 + bx] != bitmap[(by * 32 + bx) * 8 + dy]) {
                CHECK(0, "mc bitmap linear"); y = 192; break;
            }
            if (mc[6144 + y * 32 + bx] != attr_rows[y * 32 + bx]) {
                CHECK(0, "mc attr linear"); y = 192; break;
            }
        }
    }
    uint8_t mlt[12288];
    CHECK(zxn_pack_mlt_screen(bitmap, attr_rows, mlt) == 0, "pack mlt 2");
    for (int y = 0; y < 192; y++) {
        int by = y / 8, dy = y % 8;
        for (int bx = 0; bx < 32; bx++) {
            int off = ((y & 0xC0) << 5) | ((y & 7) << 8) | ((y & 0x38) << 2) | bx;
            if (mlt[off] != bitmap[(by * 32 + bx) * 8 + dy] ||
                mlt[6144 + y * 32 + bx] != attr_rows[y * 32 + bx]) {
                CHECK(0, "mlt layout"); y = 192; break;
            }
        }
    }

    uint8_t linear[12288], shr[12288];
    for (int i = 0; i < 12288; i++) linear[i] = (uint8_t)((i * 37) & 0xFF);
    CHECK(zxn_pack_shr_screen(linear, shr) == 0, "pack shr");
    for (int y = 0; y < 192; y++)
        for (int pi = 0; pi < 32; pi++) {
            int off = ((y & 0xC0) << 5) | ((y & 7) << 8) | ((y & 0x38) << 2) | pi;
            if (shr[off] != linear[y * 64 + pi * 2] ||
                shr[6144 + off] != linear[y * 64 + pi * 2 + 1]) {
                CHECK(0, "shr layout"); y = 192; break;
            }
        }

    uint8_t indices[320 * 256], out320[320 * 256];
    for (int i = 0; i < 320 * 256; i++) indices[i] = (uint8_t)((i * 13) & 0xFF);
    CHECK(zxn_pack_sl2_320x256_linear(indices, out320) == 0, "pack sl2 320");
    for (int x = 0; x < 320; x++)
        for (int y = 0; y < 256; y++)
            if (out320[x * 256 + y] != indices[y * 320 + x]) {
                CHECK(0, "sl2 320 layout"); x = 320; break;
            }
    uint8_t nib[256 * 640], out640[256 * 320];
    for (int i = 0; i < 256 * 640; i++) nib[i] = (uint8_t)(i & 0x0F);
    CHECK(zxn_pack_sl2_640x256_linear(nib, out640) == 0, "pack sl2 640");
    for (int x = 0; x < 640; x += 2)
        for (int y = 0; y < 256; y++) {
            uint8_t want = (uint8_t)(((nib[y * 640 + x] & 15) << 4) | (nib[y * 640 + x + 1] & 15));
            if (out640[(x / 2) * 256 + y] != want) { CHECK(0, "sl2 640 layout"); x = 640; break; }
        }

    uint8_t pal_bytes[600];
    size_t len = 0;
    rgba_t pal9[3] = {{.p = {0, 0, 0, 255}}, {.p = {255, 0, 0, 255}}, {.p = {0, 255, 255, 255}}};
    CHECK(zxn_encode_palette_bytes(pal9, 3, 9, pal_bytes, &len) == 0 && len == 6, "palette 9bit encode");
    CHECK(pal_bytes[2] == 0xE0 && pal_bytes[3] == 0, "palette 9bit red bytes");
    CHECK(zxn_encode_palette_bytes(pal9, 3, 8, pal_bytes, &len) == 0 && len == 3, "palette 8bit encode");
    CHECK(zxn_encode_palette_bytes(pal9, 3, 7, pal_bytes, &len) != 0, "palette bad bits rejected");

    rgba_t ink[16], pap[16];
    for (int i = 0; i < 16; i++) { ink[i] = (rgba_t){.p = {(uint8_t)(i * 17), 0, 0, 255}}; pap[i] = (rgba_t){.p = {0, (uint8_t)(i * 17), 0, 255}}; }
    CHECK(zxn_build_ulanext_extension(0x0F, ink, 16, pap, 16, 9, pal_bytes, &len) == 0, "ulanext ext 0F");
    CHECK(len == 1 + 32 * 2, "ulanext ext 0F length");
    CHECK(pal_bytes[0] == 0x0F, "ulanext ext mask byte");
    CHECK(zxn_build_ulanext_extension(0xFF, ink, 16, pap, 16, 9, pal_bytes, &len) == 0, "ulanext ext FF");
    CHECK(len == 1 + 256 * 2 + 1, "ulanext ext FF length");
    CHECK(zxn_build_ulanext_extension(0x02, ink, 16, pap, 16, 9, pal_bytes, &len) != 0,
          "ulanext ext bad mask rejected");

    rgba_t pal64[64];
    for (int i = 0; i < 64; i++) pal64[i] = (rgba_t){.p = {(uint8_t)(i * 4), 0, 0, 255}};
    uint8_t up[64];
    CHECK(zxn_build_ulaplus_extension(pal64, up) == 0 && up[0] == 0, "ulaplus ext");
}

static void test_image_io(void)
{
    rgb_t img = make_picture(64, 48, 31);
    CHECK(zxn_image_save_ppm("/tmp/zxn_test.ppm", &img) == 0, "save ppm");
    rgb_t loaded;
    CHECK(zxn_image_load_ppm("/tmp/zxn_test.ppm", &loaded) == 0, "load ppm");
    CHECK(loaded.x == 64 && loaded.y == 48 && memcmp(loaded.dat[0], img.dat[0], 64 * 48 * sizeof(rgba_t)) == 0,
          "ppm roundtrip");
    rgb_t cropped;
    CHECK(zxn_image_crop_aspect(&loaded, 4, 3, &cropped) == 0, "crop aspect");
    CHECK(cropped.x == 64 && cropped.y == 48, "crop same aspect");
    zxn_image_free(&cropped);
    rgb_t resized;
    CHECK(zxn_image_resize(&loaded, 32, 24, &resized) == 0 && resized.x == 32 && resized.y == 24,
          "resize");
    zxn_image_free(&resized);
    zxn_image_free(&loaded);
    zxn_image_free(&img);

    /* ASCII P3 with comment */
    FILE *fp = fopen("/tmp/zxn_test_p3.ppm", "wb");
    CHECK(fp != NULL, "p3 file create");
    if (fp) {
        fputs("P3\n# comment\n2 1\n255\n255 0 0 0 128 255\n", fp);
        fclose(fp);
    }
    rgb_t p3;
    CHECK(zxn_image_load_ppm("/tmp/zxn_test_p3.ppm", &p3) == 0, "load p3");
    if (p3.dat) {
        CHECK(p3.x == 2 && p3.y == 1 && p3.dat[0][0].p[R] == 255 && p3.dat[0][0].p[G] == 0 &&
              p3.dat[0][0].p[B] == 0 && p3.dat[0][1].p[R] == 0 && p3.dat[0][1].p[G] == 128 &&
              p3.dat[0][1].p[B] == 255, "p3 pixels");
    }
    zxn_image_free(&p3);

    /* Binary P6 with CRLF header and truncated data */
    fp = fopen("/tmp/zxn_test_crlf.ppm", "wb");
    if (fp) {
        fputs("P6\r\n2 1\r\n255\r\n", fp);
        fputc(255, fp); fputc(0, fp); fputc(0, fp);
        fputc(0, fp); fputc(255, fp); fputc(0, fp);
        fclose(fp);
    }
    rgb_t crlf = {0};
    CHECK(zxn_image_load_ppm("/tmp/zxn_test_crlf.ppm", &crlf) == 0, "load crlf p6");
    if (crlf.dat) {
        CHECK(crlf.dat[0][0].p[R] == 255 && crlf.dat[0][1].p[G] == 255 && crlf.dat[0][1].p[B] == 0,
              "crlf p6 pixels");
    }
    zxn_image_free(&crlf);
    fp = fopen("/tmp/zxn_test_bad.ppm", "wb");
    if (fp) {
        fputs("P6\n2 1\n255\n", fp);
        fputc(1, fp); fputc(2, fp);
        fclose(fp);
    }
    rgb_t bad = {0};
    CHECK(zxn_image_load_ppm("/tmp/zxn_test_bad.ppm", &bad) != 0, "truncated p6 rejected");
    CHECK(bad.dat == NULL, "truncated p6 leaves out empty");
}


int main(void)
{
    test_color_and_names();
    test_palette_builders();
    test_palette_legacy_and_flat();
    test_banks();
    test_attrs_and_shr();
    test_dither_legacy_and_new();
    test_packing();
    test_image_io();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}

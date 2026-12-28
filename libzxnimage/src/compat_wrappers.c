#include "../zxnimage.h"

/* Colour helpers */
rgba_t zxn_quantize_9bit(rgba_t c) { return retro_quantize_9bit(c); }
rgba_t zxn_quantize_8bit(rgba_t c) { return retro_quantize_8bit(c); }
uint8_t zxn_rgb_to_8bit_byte(rgba_t c) { return retro_rgb_to_8bit_byte(c); }
void zxn_rgb_to_9bit_bytes(rgba_t c, uint8_t *byte0, uint8_t *byte1)
{
    retro_rgb_to_9bit_bytes(c, byte0, byte1);
}
rgba_t zxn_9bit_bytes_to_rgb(uint8_t byte0, uint8_t byte1)
{
    return retro_9bit_bytes_to_rgb(byte0, byte1);
}
rgba_t zxn_8bit_byte_to_rgb(uint8_t value) { return retro_8bit_byte_to_rgb(value); }
int zxn_luma(rgba_t c) { return retro_luma(c); }

/* Image helpers */
rgb_t zxn_image_alloc(int w, int h) { return retro_image_alloc(w, h); }
void zxn_image_free(rgb_t *img) { retro_image_free(img); }
int zxn_image_load_ppm(const char *path, rgb_t *out)
{
    return retro_image_load_ppm(path, out);
}
int zxn_image_save_ppm(const char *path, const rgb_t *img)
{
    return retro_image_save_ppm(path, img);
}
int zxn_image_crop_aspect(const rgb_t *src, int target_w, int target_h, rgb_t *out)
{
    return retro_image_crop_aspect(src, target_w, target_h, out);
}
int zxn_image_resize(const rgb_t *src, int w, int h, rgb_t *out)
{
    return retro_image_resize(src, w, h, out);
}

/* Palette builders */
int zxn_build_indexed_palette(const rgb_t *img, int size, rgba_t *out, int *out_n)
{
    return retro_build_indexed_palette(img, size, out, out_n);
}
int zxn_build_nodither_palette(const rgb_t *img, int size, rgba_t *out, int *out_n)
{
    return retro_build_nodither_palette(img, size, out, out_n);
}
int zxn_build_corner_mediancut_palette(const rgb_t *img, int size, rgba_t *out, int *out_n)
{
    return retro_build_corner_mediancut_palette(img, size, out, out_n);
}
int zxn_build_kmeans_palette(const rgb_t *img, int size, int bits,
                             zxn_metric_t metric, double weight_power,
                             unsigned seed, rgba_t *out, int *out_n)
{
    return retro_build_kmeans_palette(img, size, bits, metric, weight_power, seed, out, out_n);
}
int zxn_build_cube_palette(const rgb_t *img, int size, int bits,
                           zxn_metric_t metric, double weight_power,
                           unsigned seed, rgba_t *out, int *out_n)
{
    return retro_build_cube_palette(img, size, bits, metric, weight_power, seed, out, out_n);
}

/* Dither names */
const char *zxn_dither_canonical(const char *name) { return retro_dither_canonical(name); }
int zxn_dither_is_legacy(const char *name) { return retro_dither_is_legacy(name); }
int zxn_dither_classify(const char *name) { return retro_dither_classify(name); }

/* Dither options and threshold maps */
int zxn_dither_options_init(zxn_dither_options_t *opt, const char *algorithm)
{
    return retro_dither_options_init(opt, algorithm);
}
void zxn_dither_options_default(zxn_dither_options_t *opt)
{
    retro_dither_options_default(opt);
}
int zxn_bayer_matrix(int n, int *out) { return retro_bayer_matrix(n, out); }
void zxn_halftone4_ranks(int out[16]) { retro_halftone4_ranks(out); }
int zxn_blue_noise_ranks(int n, double sigma, uint32_t seed, int *out)
{
    return retro_blue_noise_ranks(n, sigma, seed, out);
}
int zxn_threshold_map(const char *algorithm, int w, int h, uint32_t seed,
                      double strength, double *out)
{
    return retro_threshold_map(algorithm, w, h, seed, strength, out);
}

/* Dither contexts and adapters */
int zxn_dither_palette(const rgb_t *img, const rgba_t *pal, int n,
                       const zxn_dither_options_t *opt,
                       uint8_t *indices_out, rgb_t *preview_out)
{
    return retro_dither_palette(img, pal, n, opt, indices_out, preview_out);
}
int zxn_dither_pairs(const rgb_t *img, const rgba_t *ink,
                     const rgba_t *paper, const zxn_dither_options_t *opt,
                     uint8_t *mask_out, rgb_t *preview_out)
{
    return retro_dither_pairs(img, ink, paper, opt, mask_out, preview_out);
}
int zxn_dither_indexed_8bit(const rgb_t *img, const rgba_t *pal, int n,
                            const zxn_dither_options_t *opt,
                            uint8_t *indices_out, rgb_t *preview_out)
{
    return retro_dither_indexed_8bit(img, pal, n, opt, indices_out, preview_out);
}
int zxn_dither_nibble_packed(const rgb_t *img, const rgba_t *pal, int n,
                             const zxn_dither_options_t *opt,
                             uint8_t *packed_out, uint8_t *nibble_grid_out,
                             rgb_t *preview_out)
{
    return retro_dither_nibble_packed(img, pal, n, opt, packed_out,
                                      nibble_grid_out, preview_out);
}
int zxn_dither_shr_two_color(const rgb_t *img, rgba_t c_paper,
                             rgba_t c_ink, const zxn_dither_options_t *opt,
                             uint8_t *linear_bitmap_out, rgb_t *preview_out)
{
    return retro_dither_shr_two_color(img, c_paper, c_ink, opt,
                                      linear_bitmap_out, preview_out);
}

/* Legacy dithers */
int zxn_legacy_dither_indexed(const rgb_t *img, const rgba_t *pal, int n,
                              const char *mode, double error_clamp,
                              uint8_t *indices_out, rgb_t *preview_out)
{
    return retro_legacy_dither_indexed(img, pal, n, mode, error_clamp,
                                       indices_out, preview_out);
}
int zxn_legacy_dither_nibble(const rgb_t *img, const rgba_t *pal, int n,
                             const char *mode, double error_clamp,
                             uint8_t *packed_out, uint8_t *nibbles_out,
                             rgb_t *preview_out)
{
    return retro_legacy_dither_nibble(img, pal, n, mode, error_clamp,
                                      packed_out, nibbles_out, preview_out);
}
int zxn_legacy_dither_shr(const rgb_t *img, rgba_t c_paper, rgba_t c_ink,
                          const char *mode, double error_clamp,
                          uint8_t *bitmap_out, rgb_t *preview_out)
{
    return retro_legacy_dither_shr(img, c_paper, c_ink, mode, error_clamp,
                                   bitmap_out, preview_out);
}

/* Generic packing */
int zxn_pack_nibbles(const uint8_t *nibble_grid, int w, int h, uint8_t *out)
{
    return retro_pack_nibbles(nibble_grid, w, h, out);
}

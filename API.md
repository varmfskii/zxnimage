# libretroimage and libzxnimage API

The code is split into two libraries:

- `libretroimage`: generic retro image support. It has image, palette,
  indexed-image and bitmap types, PPM/PAM helpers, 3:3:3 and 3:3:2 colour
  grids, palette builders, dithering, nibble packing and the generic old
  `libzxntools` helpers.
- `libzxnimage`: ZX Spectrum Next support. It requires `libretroimage` and
  adds ULAplus, ULANext, attribute selection, Next palette encoding, screen
  packing, the screen converter engine and the ZX-specific old
  `libzxntools` functions. The old `zxn_*` names of generic functions are
  kept as compatibility wrappers.

## Headers and linking

- `libretroimage/retroimage.h`: public API of `libretroimage`.
- `libzxnimage/zxnimage.h`: public API of `libzxnimage`. It includes
  `../libretroimage/retroimage.h`.
- `libzxnimage/zxntools.h`: old compatibility include. It includes `<pam.h>`
  (or `<netpbm/pam.h>` when `PAMPREFIX` is defined) and then `zxnimage.h`.
- `libzxnimage/conv.h`: shared converter engine. See
  [CONVERT.md](CONVERT.md).

```sh
# Generic library only
cc app.c -Ilibretroimage libretroimage/libretroimage.a -lm

# ZX Spectrum Next library
cc app.c -Ilibretroimage -Ilibzxnimage \
    libzxnimage/libzxnimage.a libretroimage/libretroimage.a -lm
```

For shared libraries, link `-lzxnimage -lretroimage -lm`. The library does
not need libnetpbm at link time. PAM functions read from an already open
`struct pam *` stream.

Unless stated otherwise, functions return `0` on success and `-1` on error.
Free returned allocations with the matching free function.

## Library versions

Both libraries have compile-time version macros and run-time version data.
Use the functions, not the macros, to report the version of a loaded shared
library. The macros describe the version the program was built against.

- `libretroimage`: macros `RETROIMAGE_VERSION_MAJOR`,
  `RETROIMAGE_VERSION_MINOR`, `RETROIMAGE_VERSION_PATCH`,
  `RETROIMAGE_VERSION`, `RETROIMAGE_VERSION_STRING` and `RETROIMAGE_DATE`;
  data `retro_image_version`; functions `retro_version_info` and
  `libretroimagever`.
- `libzxnimage`: macros `ZXNIMAGE_VERSION_MAJOR`,
  `ZXNIMAGE_VERSION_MINOR`, `ZXNIMAGE_VERSION_PATCH`,
  `ZXNIMAGE_VERSION`, `ZXNIMAGE_VERSION_STRING` and `ZXNIMAGE_DATE`;
  compatibility macros `ZXNV` and `ZXND`; data `zxn_image_version`; functions
  `zxn_version_info` and `libzxnimagever`.

## Public datatypes

### `libretroimage` types (`retroimage.h`)

```c
typedef union rgba_t {
    uint32_t rgba;
    uint8_t p[4];
} rgba_t;
```

One RGBA pixel. `p[R]`, `p[G]`, `p[B]` and `p[A]` access the channels; `R`,
`G`, `B` and `A` are `0`, `1`, `2` and `3`. Many algorithms ignore alpha. The
`rgba` word uses the native byte order.

```c
typedef struct rgb_t {
    int gray;
    union {
        rgba_t **dat;
        uint8_t **gdat;
    };
    int x, y;
} rgb_t;
```

An image with `x` columns and `y` rows. `gray != 0` selects 8-bit grayscale
rows in `gdat`; otherwise `dat` holds `rgba_t` rows. Allocate with
`retro_image_alloc` or `new_rgb`; free with `retro_image_free` or `free_rgb`.

```c
typedef struct pal_t {
    rgba_t *dat;
    int l;
} pal_t;

typedef struct ixed_t {
    uint8_t **dat;
    pal_t pal;
    int x, y;
} ixed_t;

typedef struct bm_t {
    uint8_t **dat;
    int x, y;
} bm_t;
```

`pal_t` is a palette with `l` colours in `dat`. `ixed_t` is an indexed image
with one byte per pixel and a palette. `bm_t` is a bitmap with packed rows.
Use `new_pal`, `new_ixed` or `new_bm` to allocate them, and the matching
`free_*` function to release them.

`retro_rgb8_t` is a small unpacked `{ uint8_t r, g, b; }` triple.

```c
typedef struct retro_version_t {
    const char *name;
    int major;
    int minor;
    int patch;
    unsigned code;           /* 0xMMmmpp */
    const char *string;      /* "M.mm.pp" */
    const char *date;        /* "YYYYMMDD" */
} retro_version_t;
```

Version information for one library. `code` uses the same value as the
`*_VERSION` macro. `zxn_version_t` aliases `retro_version_t`.

```c
typedef enum {
    RETRO_METRIC_OKLAB = 0,
    RETRO_METRIC_LINEAR,
    RETRO_METRIC_RGB
} retro_metric_t;
```

Colour distance metric: OKLab, linear RGB or gamma-encoded sRGB.

```c
typedef enum {
    RETRO_METHOD_AUTO = 0,
    RETRO_METHOD_LEGACY,
    RETRO_METHOD_KMEANS,
    RETRO_METHOD_CUBE,
    RETRO_METHOD_GRID
} retro_method_t;
```

Simple palette selection method. `AUTO` selects from the options.
`retro_palette_options_t` has `size` (2 to 256, default 16), `bits` (8 or 9,
default 9), `dither` name (default `"bayer"`), `method` (default
`RETRO_METHOD_AUTO`), `metric` (default `RETRO_METRIC_OKLAB`), `weight_power`
(`<= 0` uses the method default) and `seed`. `retro_palette_result_t` holds
`method[16]`, `pal_t palette` and `note[160]`.

```c
typedef struct {
    char algorithm[24];      /* canonical algorithm, "bayer" becomes "bayer8" */
    int linear;              /* mix in linear light (default 1) */
    int serpentine;          /* alternate scan direction (default 1) */
    double strength;         /* 0..2, default 1.0 */
    double error_clamp;      /* mixing-space error clamp, default 0.3 */
    double pair_beta;        /* palette ordered pair penalty, default 0.25 */
    int pair_candidates;     /* default 12 */
    uint32_t seed;
} retro_dither_options_t;
```

Options for the dithering engine. Use `retro_dither_options_init` or
`retro_dither_options_default` before use.

### `libzxnimage` types (`zxnimage.h`)

`zxn_rgb8_t`, `zxn_metric_t` and `zxn_dither_options_t` are aliases for
`retro_rgb8_t`, `retro_metric_t` and `retro_dither_options_t`.
`ZXN_METRIC_OKLAB`, `ZXN_METRIC_LINEAR` and `ZXN_METRIC_RGB` alias the
`RETRO_METRIC_*` values.

```c
typedef enum {
    ZXN_METHOD_AUTO = 0,
    ZXN_METHOD_LEGACY,
    ZXN_METHOD_KMEANS,
    ZXN_METHOD_CUBE,
    ZXN_METHOD_GRID,
    ZXN_METHOD_PAIR,
    ZXN_METHOD_PIXEL,
    ZXN_METHOD_INDEPENDENT,
    ZXN_METHOD_PAPER
} zxn_method_t;
```

Palette or bank building method. `AUTO` selects from the options. `GRID`
is the simple full 8-bit grid method. `PAIR`, `PIXEL`, `INDEPENDENT` and
`PAPER` apply to ULANext banks.

`zxn_palette_options_t` has these fields for `zxn_choose_palette`:

- `size`: simple palette size, 2 to 256; default 16.
- `ulanext_mask`: `0` for a simple palette, or a ULANext mask such as `0x0F`
  or `0xFF`.
- `mode`: `"scr"` for 8x8 cells, or `"shc"`/`"mlt"`/`"mc"` for 8x1 cells.
- `bits`: colour grid, 8 or 9; default 9.
- `dither`: dither name or alias; default `"bayer"`.
- `method`: `zxn_method_t`; default `ZXN_METHOD_AUTO`.
- `metric`: `zxn_metric_t`; default `ZXN_METRIC_OKLAB`.
- `beta`: bank dither-noise weight; default 0.25.
- `weight_power`: weight exponent; `<= 0` uses the method default.
- `seed`: random seed.
- `pixel_iters`: bank/pixel passes; default 6.
- `exhaustive_paper`: try every paper colour; default 1.
- `paper_shortlist`: paper shortlist size; default 16.
- `assign`: also choose attributes for banks; default 1.
- `bank_weight_power`, `bank_min_share`: experimental pair-method options.

`zxn_palette_result_t` holds the result: `method[16]`, `pal_t palette`,
`pal_t ink_bank`, `pal_t paper_bank`, `attr_rows`, `attr_cols`, `attributes`
(optional malloc'd attribute bytes), `cost`, `has_cost`, and `note[160]`.
Free it with `zxn_palette_result_free`.

`zxn_attr_ctx_t` is the attribute decoding context: `ulanext`, `ulaplus`,
`mask`, owned `pal_t palette_16` and `pal_t ulaplus_palette_64`, and borrowed
`pal_t ink_bank` and `pal_t paper_bank`.

`zxn_pair_t` holds `rgba_t paper`, `rgba_t ink`, `double error` and
`int weight` for one attribute cell.

`libzxnimage/conv.h` also defines:

- `conv_format_t`: `FMT_SCR`, `FMT_SHC`, `FMT_SHR`, `FMT_MLT`, `FMT_MC`,
  `FMT_NXI`, `FMT_SL2`, `FMT_SLR`, `FMT_RAD`.
- `conv_cmd_t`: one command description: `name`, `fmt`, `decode`, `options`
  and `summary`.
- `conv_cfg_t`: parsed converter options and defaults, including paths,
  colour-bit flags, ULANext/ULAplus options, dither options, palette method
  options, `prog` and `verbose`.

### Constants and macros

- `RETRO_MAX_PALETTE_COLORS`: 257; `RETRO_MAX_PALETTE_SIZE`: 256.
- `ZXN_MAX_PALETTE_COLORS`: alias for `RETRO_MAX_PALETTE_COLORS`;
  `ZXN_MAX_ULA_ENTRIES`: 256.
- `R`, `G`, `B`, `A`: channel indexes 0 to 3.
- `PAL3TO8(x)` / `PAL8TO3(x)`: expand/reduce 3-bit palette values.
- `ULACOLOURS`: initializer for the 16 standard ULA colours.
- `RETROIMAGE_VERSION`: `0x030000`; `RETROIMAGE_VERSION_STRING`: `"3.00.00"`;
  `RETROIMAGE_DATE`: `"20261228"`.
- `ZXNIMAGE_VERSION`: `0x030000`; `ZXNIMAGE_VERSION_STRING`: `"3.00.00"`;
  `ZXNIMAGE_DATE`: `"20261228"`.
- `ZXNV`: compatibility alias for `ZXNIMAGE_VERSION`; `ZXND`: compatibility
  alias for `ZXNIMAGE_DATE`.
- `CONV_OPT_ENCODE`, `CONV_OPT_ULA`, `CONV_OPT_SL2_RES`,
  `CONV_OPT_PAL_APPEND`, `CONV_OPT_NXI_PREFIX`: `conv_cmd_t.options` flags.

## libretroimage API

### Version functions

`retro_image_version` is the exported `retro_version_t` data object for the
loaded library.

| Function | Prototype | Description |
| --- | --- | --- |
| `retro_version_info` | `const retro_version_t *retro_version_info(void);` | Return the run-time version data of the loaded library. |
| `libretroimagever` | `int libretroimagever(int print);` | Return the version code. Print the version to stderr when `print != 0`. |

### Colour functions

| Function | Prototype | Description |
| --- | --- | --- |
| `retro_quantize_9bit` | `rgba_t retro_quantize_9bit(rgba_t c);` | Snap a colour to the 9-bit (3:3:3) grid. Alpha becomes 255. |
| `retro_quantize_8bit` | `rgba_t retro_quantize_8bit(rgba_t c);` | Snap a colour to the 8-bit (3:3:2) grid. Alpha becomes 255. |
| `retro_rgb_to_8bit_byte` | `uint8_t retro_rgb_to_8bit_byte(rgba_t c);` | Pack RGB as an 8-bit RRRGGGBB byte. |
| `retro_rgb_to_9bit_bytes` | `void retro_rgb_to_9bit_bytes(rgba_t c, uint8_t *byte0, uint8_t *byte1);` | Encode RGB as two 9-bit colour bytes. Either output pointer may be `NULL`. |
| `retro_9bit_bytes_to_rgb` | `rgba_t retro_9bit_bytes_to_rgb(uint8_t byte0, uint8_t byte1);` | Decode two 9-bit colour bytes to RGB. Alpha is 255. |
| `retro_8bit_byte_to_rgb` | `rgba_t retro_8bit_byte_to_rgb(uint8_t value);` | Decode an 8-bit RRRGGGBB byte to RGB. Alpha is 255. |
| `retro_luma` | `int retro_luma(rgba_t c);` | Return brightness `299*R + 587*G + 114*B`. |

### Dither name functions

| Function | Prototype | Description |
| --- | --- | --- |
| `retro_dither_canonical` | `const char *retro_dither_canonical(const char *name);` | Return the canonical algorithm name for a name or alias, or `NULL` if unknown. |
| `retro_dither_is_legacy` | `int retro_dither_is_legacy(const char *name);` | Return non-zero if the name is one of the original four legacy dithers. |
| `retro_dither_classify` | `int retro_dither_classify(const char *name);` | Return `0` = none, `1` = two-colour, `2` = multicolour, `-1` = unknown. |

### Image helpers

| Function | Prototype | Description |
| --- | --- | --- |
| `retro_image_alloc` | `rgb_t retro_image_alloc(int w, int h);` | Allocate a zeroed RGB image with alpha 255. Returns `x = y = 0` and `dat = NULL` on error. |
| `retro_image_free` | `void retro_image_free(rgb_t *img);` | Free an image and clear the `rgb_t` to zero. |
| `retro_image_load_ppm` | `int retro_image_load_ppm(const char *path, rgb_t *out);` | Load a P3 or P6 PPM file. Returns 0 on success, -1 on error; on error `*out` is not changed. |
| `retro_image_save_ppm` | `int retro_image_save_ppm(const char *path, const rgb_t *img);` | Save an image as a binary P6 PPM file. |
| `retro_image_crop_aspect` | `int retro_image_crop_aspect(const rgb_t *src, int target_w, int target_h, rgb_t *out);` | Center-crop `src` to the target aspect ratio and allocate `out`. |
| `retro_image_resize` | `int retro_image_resize(const rgb_t *src, int w, int h, rgb_t *out);` | Resize `src` with bilinear sampling and allocate `out`. |

### Palette builders

| Function | Prototype | Description |
| --- | --- | --- |
| `retro_build_indexed_palette` | `int retro_build_indexed_palette(const rgb_t *img, int size, rgba_t *out, int *out_n);` | Legacy indexed palette: the most frequent distinct image colours. |
| `retro_build_nodither_palette` | `int retro_build_nodither_palette(const rgb_t *img, int size, rgba_t *out, int *out_n);` | Legacy no-dither palette: median cut over image colours. |
| `retro_build_corner_mediancut_palette` | `int retro_build_corner_mediancut_palette(const rgb_t *img, int size, rgba_t *out, int *out_n);` | Legacy corner median-cut palette. |
| `retro_build_kmeans_palette` | `int retro_build_kmeans_palette(const rgb_t *img, int size, int bits, retro_metric_t metric, double weight_power, unsigned seed, rgba_t *out, int *out_n);` | K-means palette on the 8-bit or 9-bit grid. `weight_power <= 0` uses the method default. |
| `retro_build_cube_palette` | `int retro_build_cube_palette(const rgb_t *img, int size, int bits, retro_metric_t metric, double weight_power, unsigned seed, rgba_t *out, int *out_n);` | Cube palette on the 8-bit or 9-bit grid. `weight_power <= 0` uses the method default. |

All palette builders return 0 on success and -1 on error. `out_n` is at
least 2 and at most the requested size.

### Palette selection

| Function | Prototype | Description |
| --- | --- | --- |
| `retro_palette_options_default` | `void retro_palette_options_default(retro_palette_options_t *opt);` | Fill `opt` with default palette options. Does nothing if `NULL`. |
| `retro_palette_resolve_method` | `const char *retro_palette_resolve_method(const retro_palette_options_t *opt);` | Validate options and return the static method name (`grid`, `kmeans`, `cube`, `legacy`), or `NULL` if invalid. |
| `retro_choose_palette` | `int retro_choose_palette(const rgb_t *img, const retro_palette_options_t *opt, retro_palette_result_t *out);` | Choose a simple palette for `img`. `opt` may be `NULL` for defaults. Call `retro_palette_result_free` on success. |
| `retro_palette_result_free` | `void retro_palette_result_free(retro_palette_result_t *r);` | Free the palette in `r` and clear the result to zero. |

### Dither options and threshold maps

| Function | Prototype | Description |
| --- | --- | --- |
| `retro_dither_options_init` | `int retro_dither_options_init(retro_dither_options_t *opt, const char *algorithm);` | Fill `opt` with defaults and the canonical form of `algorithm`. Returns 0, or -1 for a `NULL` `opt` or unknown algorithm. |
| `retro_dither_options_default` | `void retro_dither_options_default(retro_dither_options_t *opt);` | Fill `opt` with defaults using `"floyd-steinberg"`. Does nothing if `NULL`. |
| `retro_bayer_matrix` | `int retro_bayer_matrix(int n, int *out);` | Fill `out` with an `n` by `n` Bayer rank matrix. `n` must be a power of two. |
| `retro_halftone4_ranks` | `void retro_halftone4_ranks(int out[16]);` | Fill `out` with the 4x4 halftone ranks 0 to 15. |
| `retro_blue_noise_ranks` | `int retro_blue_noise_ranks(int n, double sigma, uint32_t seed, int *out);` | Fill `out` with an `n` by `n` blue-noise rank matrix. `sigma > 0` sets the kernel width. |
| `retro_threshold_map` | `int retro_threshold_map(const char *algorithm, int w, int h, uint32_t seed, double strength, double *out);` | Fill `out` (`w*h` entries) with thresholds in `(0,1)` from a dither name. |

### Dither contexts and adapters

| Function | Prototype | Description |
| --- | --- | --- |
| `retro_dither_palette` | `int retro_dither_palette(const rgb_t *img, const rgba_t *pal, int n, const retro_dither_options_t *opt, uint8_t *indices_out, rgb_t *preview_out);` | Dither to `w*h` palette indices into the palette as given. `preview_out` may be `NULL`. |
| `retro_dither_pairs` | `int retro_dither_pairs(const rgb_t *img, const rgba_t *ink, const rgba_t *paper, const retro_dither_options_t *opt, uint8_t *mask_out, rgb_t *preview_out);` | Dither per-pixel ink/paper arrays. `mask_out` receives 1 where ink is selected. |
| `retro_dither_cells` | `int retro_dither_cells(const rgb_t *img, const rgba_t *cell_ink, const rgba_t *cell_paper, int cell_w, int cell_h, const retro_dither_options_t *opt, uint8_t *mask_out, rgb_t *preview_out);` | Dither with one ink/paper pair per cell of `cell_w` by `cell_h` pixels. Cell arrays are row-major; `mask_out` receives `w*h` bytes. |
| `retro_dither_indexed_8bit` | `int retro_dither_indexed_8bit(const rgb_t *img, const rgba_t *pal, int n, const retro_dither_options_t *opt, uint8_t *indices_out, rgb_t *preview_out);` | Dither to 8-bit indices (`w*h` bytes). |
| `retro_dither_nibble_packed` | `int retro_dither_nibble_packed(const rgb_t *img, const rgba_t *pal, int n, const retro_dither_options_t *opt, uint8_t *packed_out, uint8_t *nibble_grid_out, rgb_t *preview_out);` | Dither to nibbles: `(w/2)*h` high-nibble-first bytes and an optional `w*h` nibble grid. |
| `retro_dither_shr_two_color` | `int retro_dither_shr_two_color(const rgb_t *img, rgba_t c_paper, rgba_t c_ink, const retro_dither_options_t *opt, uint8_t *linear_bitmap_out, rgb_t *preview_out);` | Dither a 512x192 two-colour image to a row-major linear bitmap (`(w/8)*h` bytes). |

Each returns 0 on success and -1 on error. `preview_out` may be `NULL`.

### Legacy dithering

| Function | Prototype | Description |
| --- | --- | --- |
| `retro_legacy_dither_indexed` | `int retro_legacy_dither_indexed(const rgb_t *img, const rgba_t *pal, int n, const char *mode, double error_clamp, uint8_t *indices_out, rgb_t *preview_out);` | Legacy indexed dither. `mode` is `none`, `bayer`, `floyd-steinberg` or `atkinson`. |
| `retro_legacy_dither_nibble` | `int retro_legacy_dither_nibble(const rgb_t *img, const rgba_t *pal, int n, const char *mode, double error_clamp, uint8_t *packed_out, uint8_t *nibbles_out, rgb_t *preview_out);` | Legacy nibble dither: `(w/2)*h` packed bytes and an optional `w*h` nibble grid. |
| `retro_legacy_dither_shr` | `int retro_legacy_dither_shr(const rgb_t *img, rgba_t c_paper, rgba_t c_ink, const char *mode, double error_clamp, uint8_t *bitmap_out, rgb_t *preview_out);` | Legacy two-colour dither to a linear bitmap. Width must be a multiple of 8. |
| `retro_legacy_dither_cells` | `int retro_legacy_dither_cells(const rgb_t *img, const rgba_t *cell_ink, const rgba_t *cell_paper, int cell_w, int cell_h, const char *mode, double error_clamp, uint8_t *mask_out, rgb_t *preview_out);` | Legacy attribute-cell dither with one ink/paper pair per cell. `mask_out` receives `w*h` bytes set to 1 for ink. |

`error_clamp` is in 0 to 255 units. Each returns 0 on success and -1 on error.
`preview_out` may be `NULL`.

### Packing

| Function | Prototype | Description |
| --- | --- | --- |
| `retro_pack_nibbles` | `int retro_pack_nibbles(const uint8_t *nibble_grid, int w, int h, uint8_t *out);` | Pack a row-major nibble grid (`w` even, values 0 to 15) into high-nibble-first bytes (`(w/2)*h` bytes). |

### Generic old `libzxntools` API

| Function | Prototype | Description |
| --- | --- | --- |
| `new_bm` | `bm_t new_bm(int x, int y);` | Allocate a packed bitmap. Returns a zeroed `bm_t` on failure. |
| `new_ixed` | `ixed_t new_ixed(int x, int y, int d);` | Allocate an indexed image with a `d`-entry palette. |
| `new_pal` | `pal_t new_pal(int d);` | Allocate a `d`-entry palette. |
| `new_rgb` | `rgb_t new_rgb(int x, int y, int gray);` | Allocate an RGB or 8-bit grayscale image. |
| `free_bm` | `void free_bm(bm_t i);` | Free a bitmap. |
| `free_ixed` | `void free_ixed(ixed_t i);` | Free an indexed image and its palette. |
| `free_pal` | `void free_pal(pal_t p);` | Free a palette. |
| `free_rgb` | `void free_rgb(rgb_t r);` | Free an image. |
| `readbm` | `bm_t readbm(struct pam *in);` | Read a PBM bitmap from an open PAM stream. |
| `readixed` | `ixed_t readixed(struct pam *in, pal_t pal);` | Read an image from PAM and map it to `pal`. |
| `readrgb` | `rgb_t readrgb(struct pam *in);` | Read an RGB or grayscale image from an open PAM stream. |
| `readpal` | `pal_t readpal(int len, FILE *palfile);` | Read `len` `rgba_t` entries. Returns an empty palette on error. |
| `writebm` | `void writebm(bm_t bm, FILE *out);` | Write a P4 PBM bitmap. |
| `writeixed` | `void writeixed(ixed_t v, int gray, FILE *out);` | Write an indexed image as PGM (`gray != 0`) or PPM. |
| `writergb` | `void writergb(rgb_t v, FILE *out);` | Write an image as P5 PGM (`gray != 0`) or P6 PPM. |
| `writepal` | `void writepal(pal_t pal, FILE *out);` | Write `pal.l` raw `rgba_t` entries. |
| `showpal` | `void showpal(pal_t pal, FILE *out);` | Print palette entries. |
| `decimate` | `rgb_t decimate(rgb_t in, int xoff, int yoff, int xstep, int ystep);` | Subsample an image. |
| `rgb2index` | `ixed_t rgb2index(rgb_t rgb, pal_t pal);` | Map an RGB image to palette indices and copy `pal`. |
| `palix` | `int palix(rgba_t color, pal_t pal);` | Index of the nearest palette colour to `color`. |
| `palixg` | `int palixg(uint8_t gray, pal_t pal);` | Index of the nearest palette colour to a gray byte. |
| `col_dist` | `int col_dist(rgba_t a, rgba_t b);` | Squared RGB distance. |
| `col_distg` | `int col_distg(uint8_t a, rgba_t b);` | Weighted distance between a gray byte and a colour. |
| `get_verbose` | `int get_verbose(void);` | Return the legacy verbose level. |
| `set_verbose` | `void set_verbose(int v);` | Set the legacy verbose level. |

## libzxnimage API

### Version functions

`zxn_image_version` is the exported `retro_version_t` data object for the
loaded library.

| Function | Prototype | Description |
| --- | --- | --- |
| `zxn_version_info` | `const retro_version_t *zxn_version_info(void);` | Return the run-time version data of the loaded library. |
| `libzxnimagever` | `int libzxnimagever(int print);` | Return the version code. Print the version to stderr when `print != 0`. |

### ZX-specific colour and palette functions

| Function | Prototype | Description |
| --- | --- | --- |
| `zxn_rgb_to_ulaplus_byte` | `uint8_t zxn_rgb_to_ulaplus_byte(rgba_t c);` | Pack RGB as a ULAplus GGGRRRBB byte. |
| `zxn_resolve_ulanext_mask` | `int zxn_resolve_ulanext_mask(int ink_colors, int paper_colors, uint8_t *mask);` | Resolve a ULANext mask from a count (`-1` = not given). Returns 0, or -1 for invalid input. |
| `zxn_ulanext_tier` | `int zxn_ulanext_tier(uint8_t mask, int *n_ink, int *n_paper);` | Return ink and paper tier sizes for a mask. Either pointer may be `NULL`. |
| `zxn_classic_16_palette` | `void zxn_classic_16_palette(rgba_t out[16], rgba_t bright_black);` | Build the 16-colour ULA/TS2068 palette; `out[8]` becomes `bright_black`. |

### Palette selection

| Function | Prototype | Description |
| --- | --- | --- |
| `zxn_palette_options_default` | `void zxn_palette_options_default(zxn_palette_options_t *opt);` | Fill `opt` with defaults. Does nothing if `NULL`. |
| `zxn_palette_resolve_method` | `const char *zxn_palette_resolve_method(const zxn_palette_options_t *opt);` | Validate options and return the static method name, or `NULL` if invalid. |
| `zxn_choose_palette` | `int zxn_choose_palette(const rgb_t *img, const zxn_palette_options_t *opt, zxn_palette_result_t *out);` | Choose a simple palette or ULANext banks. `opt` may be `NULL` for defaults. Call `zxn_palette_result_free` on success. |
| `zxn_palette_result_free` | `void zxn_palette_result_free(zxn_palette_result_t *r);` | Free palettes and attributes in `r` and clear it to zero. |

### Attributes

| Function | Prototype | Description |
| --- | --- | --- |
| `zxn_attr_ctx_init` | `int zxn_attr_ctx_init(zxn_attr_ctx_t *ctx);` | Initialise a classic context with bright black `(0,0,0)` and no banks. |
| `zxn_attr_ctx_init_bright` | `int zxn_attr_ctx_init_bright(zxn_attr_ctx_t *ctx, rgba_t bright_black);` | Initialise a classic context with a custom bright black. |
| `zxn_attr_ctx_free` | `void zxn_attr_ctx_free(zxn_attr_ctx_t *ctx);` | Free owned palettes and clear `ctx`. Borrowed banks are not freed. |
| `zxn_decode_attribute_colors` | `void zxn_decode_attribute_colors(uint8_t attr_byte, const zxn_attr_ctx_t *ctx, rgba_t *ink, rgba_t *paper);` | Decode an attribute byte to ink and paper colours. Missing banks fall back to black. |
| `zxn_choose_attributes` | `int zxn_choose_attributes(const rgb_t *img, const zxn_attr_ctx_t *ctx, int mode_8x1, uint8_t *attrs_out);` | Choose a 24x32 (8x8 cells) or 192x32 (8x1 cells) attribute grid. Returns rows written, or -1. |
| `zxn_expand_attributes_to_scanlines` | `int zxn_expand_attributes_to_scanlines(const uint8_t *attrs, int rows, int mode_8x1, uint8_t *out_192x32);` | Expand 24x32 or 192x32 attributes to the 192x32 scanline grid. |
| `zxn_find_unconstrained_best_pairs` | `int zxn_find_unconstrained_best_pairs(const rgb_t *helper_9bit, int mode_8x1, zxn_pair_t *out);` | Find the best two-colour pair for each cell of a 256x192 helper image. |
| `zxn_choose_shr_two_colors` | `uint8_t zxn_choose_shr_two_colors(const rgb_t *img, const zxn_attr_ctx_t *ctx, rgba_t *c_paper, rgba_t *c_ink);` | Choose the best two colours for a 512x192 SHR image. Returns the attribute byte (`0x38` on error). |

### Attribute dithering

| Function | Prototype | Description |
| --- | --- | --- |
| `zxn_legacy_dither_ordered_bayer` | `int zxn_legacy_dither_ordered_bayer(const rgb_t *img, const uint8_t *attr_scanlines_192x32, const zxn_attr_ctx_t *ctx, int use_bayer, uint8_t *bitmap_grid_out, rgb_t *preview_out);` | Ordered or two-colour dither using 192x32 attributes. `bitmap_grid_out` receives `24*32*8` bytes. |
| `zxn_legacy_dither_error_diffusion` | `int zxn_legacy_dither_error_diffusion(const rgb_t *img, const uint8_t *attr_scanlines_192x32, const zxn_attr_ctx_t *ctx, const char *kernel, double error_clamp, uint8_t *bitmap_grid_out, rgb_t *preview_out);` | Error-diffusion dither using 192x32 attributes. `bitmap_grid_out` receives `24*32*8` bytes. |
| `zxn_dither_attribute_cells` | `int zxn_dither_attribute_cells(const rgb_t *img, const uint8_t *attr_scanlines_192x32, const zxn_attr_ctx_t *ctx, const zxn_dither_options_t *opt, uint8_t *bitmap_grid_out, rgb_t *preview_out);` | Dither attribute cells with the new engine. `bitmap_grid_out` receives `24*32*8` bytes. |

`preview_out` may be `NULL` in all three functions.

### Packing and palette encoding

| Function | Prototype | Description |
| --- | --- | --- |
| `zxn_pack_zx_screen` | `int zxn_pack_zx_screen(const uint8_t *bitmap_grid, const uint8_t *attr_grid, uint8_t *out);` | Pack a ZX Spectrum screen (`6912` bytes). |
| `zxn_pack_shc_screen` | `int zxn_pack_shc_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows, uint8_t *out);` | Pack an SHC screen (`12288` bytes). |
| `zxn_pack_mlt_screen` | `int zxn_pack_mlt_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows, uint8_t *out);` | Pack an MLT screen (`12288` bytes). |
| `zxn_pack_mc_screen` | `int zxn_pack_mc_screen(const uint8_t *bitmap_grid, const uint8_t *attr_rows, uint8_t *out);` | Pack an MC screen (`12288` bytes). |
| `zxn_pack_shr_screen` | `int zxn_pack_shr_screen(const uint8_t *linear_bitmap, uint8_t *out);` | Pack a 512x192 SHR linear bitmap (`12288` bytes). |
| `zxn_pack_sl2_320x256_linear` | `int zxn_pack_sl2_320x256_linear(const uint8_t *indices, uint8_t *out);` | Convert 320x256 row-major indices to column-major Layer 2 (`81920` bytes). |
| `zxn_pack_sl2_640x256_linear` | `int zxn_pack_sl2_640x256_linear(const uint8_t *nibble_grid, uint8_t *out);` | Pack a 640x256 nibble grid to column-pair Layer 2 (`81920` bytes). |
| `zxn_encode_palette_bytes` | `int zxn_encode_palette_bytes(const rgba_t *pal, int n, int bits, uint8_t *out, size_t *out_len);` | Encode `n` colours as 8-bit bytes or 9-bit byte pairs. `bits` is 8 or 9. `out_len` may be `NULL`. |
| `zxn_build_ulanext_extension` | `int zxn_build_ulanext_extension(uint8_t mask, const rgba_t *ink_bank, int ink_n, const rgba_t *paper_bank, int paper_n, int bits, uint8_t *out, size_t *out_len);` | Build a ULANext extension: mask, ink entries, then paper entries. `out_len` may be `NULL`. |
| `zxn_build_ulaplus_extension` | `int zxn_build_ulaplus_extension(const rgba_t pal64[64], uint8_t out[64]);` | Encode a 64-colour ULAplus palette to 64 bytes. |

### ZX-specific old `libzxntools` API

| Function | Prototype | Description |
| --- | --- | --- |
| `palette` | `pal_t palette(int n);` | Build a standard palette: `n = 1` (2 colours), `2` (4), `4` (16 ULA), `8` (256). |
| `plus3dos` | `uint32_t plus3dos(uint8_t *buf);` | Check a PLUS3DOS header and checksum. Returns payload size, or 0 if invalid. |
| `nextpal` | `void nextpal(pal_t pal, FILE *out);` | Write up to 256 palette entries as 9-bit Next palette bytes. |
| `writezxn` | `void writezxn(ixed_t ixed, int width, int height, int depth, int swap, FILE *out);` | Write raw indexed bytes. `swap != 0` swaps order within each byte. |
| `libzxntoolsver` | `int libzxntoolsver(int print);` | Return the legacy `libzxntools` version number; print it to stderr when `print != 0`. |

### Compatibility wrappers for generic functions

These names are declared in `zxnimage.h` and call the matching `retro_*`
function:

```c
rgba_t zxn_quantize_9bit(rgba_t c);
rgba_t zxn_quantize_8bit(rgba_t c);
uint8_t zxn_rgb_to_8bit_byte(rgba_t c);
void zxn_rgb_to_9bit_bytes(rgba_t c, uint8_t *byte0, uint8_t *byte1);
rgba_t zxn_9bit_bytes_to_rgb(uint8_t byte0, uint8_t byte1);
rgba_t zxn_8bit_byte_to_rgb(uint8_t value);
int zxn_luma(rgba_t c);
const char *zxn_dither_canonical(const char *name);
int zxn_dither_is_legacy(const char *name);
int zxn_dither_classify(const char *name);
int zxn_dither_options_init(zxn_dither_options_t *opt, const char *algorithm);
void zxn_dither_options_default(zxn_dither_options_t *opt);
int zxn_bayer_matrix(int n, int *out);
void zxn_halftone4_ranks(int out[16]);
int zxn_blue_noise_ranks(int n, double sigma, uint32_t seed, int *out);
int zxn_threshold_map(const char *algorithm, int w, int h, uint32_t seed,
                      double strength, double *out);
int zxn_dither_palette(const rgb_t *img, const rgba_t *pal, int n,
                       const zxn_dither_options_t *opt,
                       uint8_t *indices_out, rgb_t *preview_out);
int zxn_dither_pairs(const rgb_t *img, const rgba_t *ink,
                     const rgba_t *paper, const zxn_dither_options_t *opt,
                     uint8_t *mask_out, rgb_t *preview_out);
int zxn_dither_indexed_8bit(const rgb_t *img, const rgba_t *pal, int n,
                            const zxn_dither_options_t *opt,
                            uint8_t *indices_out, rgb_t *preview_out);
int zxn_dither_nibble_packed(const rgb_t *img, const rgba_t *pal, int n,
                             const zxn_dither_options_t *opt,
                             uint8_t *packed_out, uint8_t *nibble_grid_out,
                             rgb_t *preview_out);
int zxn_dither_shr_two_color(const rgb_t *img, rgba_t c_paper,
                             rgba_t c_ink, const zxn_dither_options_t *opt,
                             uint8_t *linear_bitmap_out, rgb_t *preview_out);
int zxn_legacy_dither_indexed(const rgb_t *img, const rgba_t *pal, int n,
                              const char *mode, double error_clamp,
                              uint8_t *indices_out, rgb_t *preview_out);
int zxn_legacy_dither_nibble(const rgb_t *img, const rgba_t *pal, int n,
                             const char *mode, double error_clamp,
                             uint8_t *packed_out, uint8_t *nibbles_out,
                             rgb_t *preview_out);
int zxn_legacy_dither_shr(const rgb_t *img, rgba_t c_paper, rgba_t c_ink,
                          const char *mode, double error_clamp,
                          uint8_t *bitmap_out, rgb_t *preview_out);
int zxn_build_indexed_palette(const rgb_t *img, int size, rgba_t *out, int *out_n);
int zxn_build_nodither_palette(const rgb_t *img, int size, rgba_t *out, int *out_n);
int zxn_build_corner_mediancut_palette(const rgb_t *img, int size, rgba_t *out, int *out_n);
int zxn_build_kmeans_palette(const rgb_t *img, int size, int bits,
                             zxn_metric_t metric, double weight_power,
                             unsigned seed, rgba_t *out, int *out_n);
int zxn_build_cube_palette(const rgb_t *img, int size, int bits,
                           zxn_metric_t metric, double weight_power,
                           unsigned seed, rgba_t *out, int *out_n);
int zxn_pack_nibbles(const uint8_t *nibble_grid, int w, int h, uint8_t *out);
rgb_t zxn_image_alloc(int w, int h);
void zxn_image_free(rgb_t *img);
int zxn_image_load_ppm(const char *path, rgb_t *out);
int zxn_image_save_ppm(const char *path, const rgb_t *img);
int zxn_image_crop_aspect(const rgb_t *src, int target_w, int target_h,
                          rgb_t *out);
int zxn_image_resize(const rgb_t *src, int w, int h, rgb_t *out);
```

Each wrapper has the same description and return value as the matching
`retro_*` function above.

## Screen converter engine (`conv.h`)

These functions are shared by the separate converter commands in
[CONVERT.md](CONVERT.md).

| Function | Prototype | Description |
| --- | --- | --- |
| `conv_parse_args` | `int conv_parse_args(int argc, char **argv, conv_cfg_t *cfg, const conv_cmd_t *cmd);` | Parse arguments into `cfg` and fill defaults. Returns 0, or -1 for a bad option or missing input. Help, version and usage errors exit. |
| `conv_format_name` | `const char *conv_format_name(int fmt);` | Return the short format name, or `"?"` if unknown. |
| `conv_encode` | `int conv_encode(const rgb_t *src, const conv_cfg_t *cfg, uint8_t **out, size_t *out_len, rgba_t *pal_out, int *pal_n);` | Encode `src` to malloc'd screen bytes and palette. |
| `conv_decode` | `int conv_decode(const uint8_t *data, size_t len, const conv_cfg_t *cfg, rgb_t *img_out, rgba_t *pal_out, int *pal_n);` | Decode screen bytes to an allocated image and palette. |
| `conv_run` | `int conv_run(conv_cfg_t *cfg);` | Read input, encode or decode, and write the named output files. Returns 0, or 1 on error. |
| `conv_palette_load` | `int conv_palette_load(const char *path, rgba_t *out, int max, int *out_n);` | Load a text or binary palette file with at most `max` colours. |
| `conv_decode_palette` | `int conv_decode_palette(const uint8_t *pal_bytes, size_t pal_len, int n_colors, rgba_t *out, int *out_n);` | Decode 8-bit or 9-bit palette bytes. |
| `conv_load_external_palette` | `int conv_load_external_palette(const char *path, rgba_t *out, int *out_n);` | Load an external palette file with the library palette limit. |

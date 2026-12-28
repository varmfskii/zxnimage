# libzxnimage

C implementation of the algorithms used by the Python `zxnext_converter`
(`python/zxnext_converter/zxnext_gfx`). It is self-contained and needs only
`libm`, so it can be used without libnetpbm.

## What is included

- Colour helpers: 9-bit / 8-bit Next quantization, palette byte encoding,
  ULAplus GGGRRRBB encoding, ULANext tier/mask resolution.
- Simple palette selection: legacy frequency, weighted median-cut
  (no-dither), corner-anchor + median-cut, weighted k-means in RGB / linear /
  OKLab, robust RGB-box corners + k-means ("cube"), and the full 8-bit grid.
- ULANext ink/paper bank solvers: legacy pairs, cell-pair space fit
  (`pair`), alternating pixel-level solver (`pixel` / `independent`), and the
  exhaustive/shortlist paper search for tier `$FF` (`paper`), plus matched
  attribute assignment.
- Attribute selection for classic ULA, ULAplus and ULANext (8x8 `scr` and
  8x1 `shc`/`mlt`/`mc` cells), SHR two-colour choice, and unconstrained
  best-pair search.
- Legacy dithering engine: indexed 8-bit, nibble-packed, ordered Bayer,
  Floyd-Steinberg / Atkinson error diffusion, SHR two-colour bitmap.
- New dithering engine: `none`, `bayer2/4/8/16`, `halftone4`, `bluenoise`
  (void-and-cluster), `noise`, `floyd-steinberg`, `jarvis`, `stucki`,
  `burkes`, `sierra`, `sierra2`, `sierra-lite`, `atkinson`, `riemersma`,
  linear-light mixing, threshold maps, palette and ink/paper pair contexts,
  and drop-in adapters.
- Screen packing: SCR, SHC, MLT, MC, SHR, SL2 320x256 / 640x256, nibble data,
  palette bytes, ULANext and ULAplus extension blocks.
- Basic image helpers: allocate/free, PPM load/save, aspect-ratio crop and
  bilinear resize.

## Old libzxntools API

The old `libzxntools` types and functions are also part of `libzxnimage`.
The new `zxn_*` functions use the old `rgba_t` pixel type, the old `rgb_t`
image type, the old `pal_t` palette type and the old `R`, `G`, `B`, `A`,
`PAL3TO8` and `PAL8TO3` macros. Include `zxntools.h` (or `zxnimage.h`) and
link with `libzxnimage.a`:

- Types: `rgba_t`, `rgb_t`, `pal_t`, `ixed_t`, `bm_t`, and the old macros
  (`R`, `G`, `B`, `A`, `PAL3TO8`, `PAL8TO3`, `ULACOLOURS`, `ZXNV`, `ZXND`).
- Allocation and image helpers: `new_bm`, `new_rgb`, `new_pal`, `new_ixed`,
  `free_bm`, `free_rgb`, `free_pal`, `free_ixed`, `decimate`, `rgb2index`,
  `palix`, `palixg`, `col_dist`, `col_distg`, `plus3dos`.
- File I/O: `readbm`, `readrgb`, `readixed`, `readpal`, `writebm`, `writergb`,
  `writeixed`, `writepal`, `showpal`, `nextpal`, `writezxn`.
- Utility: `get_verbose`, `set_verbose`, `libzxntoolsver`.

The `readbm`, `readrgb` and `readixed` functions keep the old `struct pam *`
API. As in the old header, `zxntools.h` includes `<pam.h>` (or
`<netpbm/pam.h>` when `PAMPREFIX` is defined). They read rows directly from
the open PAM stream, so `libzxnimage` does not need libnetpbm at link time.
The new `zxn_*` functions use the old `rgba_t` pixel type, the old `rgb_t`
image type and the old `pal_t` palette type, so both APIs share the same core
types.

## New API

Include `zxnimage.h` and link with `libzxnimage.a` (or `.so`):

```c
#include "zxnimage.h"

rgb_t img;
zxn_image_load_ppm("input.ppm", &img);

zxn_palette_options_t opt;
zxn_palette_options_default(&opt);
opt.size = 16;
opt.dither = "floyd-steinberg";     /* auto method resolves to "cube" */

zxn_palette_result_t res;
if (zxn_choose_palette(&img, &opt, &res) == 0) {
    /* res.palette.dat[0..res.palette.l-1], res.method */
}
zxn_palette_result_free(&res);
zxn_image_free(&img);
```

For ULANext banks set `opt.ulanext_mask` (for example `0x0F` or `0xFF`),
`opt.mode` (`"scr"` or `"shc"`/`"mlt"`/`"mc"`), and read
`res.ink_bank.dat`, `res.ink_bank.l`, `res.paper_bank.dat`,
`res.paper_bank.l` and `res.attributes`.

Dithering:

```c
zxn_dither_options_t dop;
zxn_dither_options_init(&dop, "floyd-steinberg"); /* or any name / alias */
dop.linear = 1;          /* 0 = gamma-encoded sRGB */
dop.strength = 1.0;
dop.error_clamp = 0.3;   /* mixing-space units */

uint8_t *indices = malloc((size_t)img.x * (size_t)img.y);
zxn_dither_indexed_8bit(&img, pal, 16, &dop, indices, NULL);
```

The other entry points follow the Python module layout: `zxn_dither_palette`,
`zxn_dither_pairs`, `zxn_dither_nibble_packed`, `zxn_dither_shr_two_color`,
`zxn_dither_attribute_cells`, `zxn_legacy_dither_*`, `zxn_choose_attributes`,
`zxn_pack_*`, `zxn_build_ulanext_extension`, and so on.

## Notes on Python compatibility

All deterministic algorithms (legacy palettes, median-cut variants, attribute
solvers, legacy and new deterministic dithers, packing, palette encoding and
legacy ULANext banks) reproduce the Python reference byte for byte. See
`tests/compare_python.py`, which builds the library and compares outputs on the
same synthetic fixture used by the Python tests. It needs `numpy` and `Pillow`.

Stochastic solvers (`kmeans`, `cube`, `pair`, `pixel`, `independent`, `paper`,
and the `bluenoise` / `noise` dithers) use this library's own deterministic
random number generator instead of NumPy's generator. They are algorithmically
equivalent and reproducible with the same `seed`, but their exact colour
choices can differ from a given NumPy run.

## Building and tests

```sh
make            # builds libzxnimage.a and libzxnimage.so
make test       # runs the C test suite
make parity     # optional parity check against Python (needs numpy, Pillow)
```

## Screen converter support

`conv.h` adds the shared engine for the top-level screen converter commands
(`ppmtoscr`, `scrtoppm`, `ppmtoshc`, `shctoppm`, `ppmtomlt`, `mltoppm`,
`ppmtomc`, `mctoppm`, `ppmtoshr`, `shrtoppm`, `ppmtosl2`, `sl2toppm`,
`ppmtoslr`, `slrtoppm`, `ppmtorad`, `radtoppm`, `pptonxi`, `nxitoppm`).
It contains option parsing (`conv_parse_args`), encoding (`conv_encode`),
decoding (`conv_decode`), file I/O (`conv_run`) and external palette loading
(`conv_palette_load`). Each command is a separate program in its own directory
that selects its format, direction and allowed option groups.

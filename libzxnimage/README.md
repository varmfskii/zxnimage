# libzxnimage

ZX Spectrum Next image library. It is built on the generic
[`libretroimage`](../libretroimage/README.md) library and implements the
`zxnext_converter` algorithms and the ZX-specific parts of the old
`libzxntools` API.

## What is included

- ULAplus and ULANext colour helpers, 16-colour classic palette, mask and
  tier resolution.
- Simple palette selection and ULANext ink/paper bank solvers: legacy pairs,
  cell-pair space fit (`pair`), alternating pixel solver (`pixel` /
  `independent`) and exhaustive/shortlist paper search (`paper`), plus matched
  attribute assignment.
- Attribute selection for classic ULA, ULAplus and ULANext (8x8 `scr` and
  8x1 `shc`/`mlt`/`mc` cells), SHR two-colour choice, ZX attribute decoding
  for the generic cell dithers and unconstrained best-pair search.
- Screen packing: SCR, SHC, MLT, MC, SHR, SL2 320x256 / 640x256, palette
  bytes, ULANext and ULAplus extension blocks.
- ZX-specific old `libzxntools` functions: `palette`, `nextpal`, `writezxn`,
  `plus3dos` and `libzxntoolsver`.
- Version data and functions: `zxn_image_version`, `zxn_version_info` and
  `libzxnimagever`, plus `ZXNIMAGE_VERSION*` and compatibility `ZXNV`/`ZXND`
  macros.

Screen file formats and screen memory layouts are owned by this library.
The generic image, palette, dither and byte packing operations come from
`libretroimage`.

The generic image, palette, dither and old I/O functions are in
`libretroimage`. The old `zxn_*` names of those generic functions are kept as
compatibility wrappers in `libzxnimage`.

## Build and test

```sh
make
make test
```

This builds `libzxnimage.a` and `libzxnimage.so` and builds the required
`libretroimage` library. The public headers are `zxnimage.h`, `zxntools.h`
and `conv.h`. See [../API.md](../API.md) for the full function reference.

```c
#include "zxnimage.h"

rgb_t img;
zxn_image_load_ppm("input.ppm", &img);

zxn_palette_options_t opt;
zxn_palette_options_default(&opt);
opt.size = 16;
opt.dither = "floyd-steinberg";

zxn_palette_result_t res;
if (zxn_choose_palette(&img, &opt, &res) == 0) {
    /* res.palette.dat[0..res.palette.l-1], res.method */
}
zxn_palette_result_free(&res);
zxn_image_free(&img);
```

Link with both libraries:

```sh
cc app.c -Ilibretroimage -Ilibzxnimage \
    libzxnimage/libzxnimage.a libretroimage/libretroimage.a -lm
```

## Notes on Python compatibility

All deterministic algorithms (legacy palettes, median-cut variants, attribute
solvers, legacy and new deterministic dithers, packing, palette encoding and
legacy ULANext banks) reproduce the Python reference byte for byte. See
`tests/compare_python.py`, which builds the libraries and compares outputs on
the same synthetic fixture used by the Python tests. It needs `numpy` and
`Pillow`.

Stochastic solvers (`kmeans`, `cube`, `pair`, `pixel`, `independent`, `paper`,
and the `bluenoise` / `noise` dithers) use this library's own deterministic
random number generator instead of NumPy's generator. They are algorithmically
equivalent and reproducible with the same `seed`, but their exact colour
choices can differ from a given NumPy run.

## Screen converter support

`conv.h` adds the shared engine for the top-level screen converter commands
(`ppmtoscr`, `scrtoppm`, and the other 16 commands). Each command is a
separate program in its own directory. See
[../CONVERT.md](../CONVERT.md).

# libretroimage

Generic retro image library. It provides the shared image, palette and
dithering code used by `libzxnimage` and by other retro target tools.

## What is included

- Types and macros: `rgba_t`, `rgb_t`, `pal_t`, `ixed_t`, `bm_t`,
  `retro_rgb8_t`, `R`, `G`, `B`, `A`, `PAL3TO8` and `PAL8TO3`.
- Colour helpers: 9-bit (3:3:3) and 8-bit (3:3:2) quantization, palette byte
  encoding, decoding and luma.
- Image helpers: allocate/free, PPM load/save, aspect-ratio crop and bilinear
  resize.
- Palette builders: indexed frequency, median-cut variants, k-means and cube
  in RGB, linear RGB or OKLab, plus automatic palette selection.
- Dithering: name resolution, threshold maps (Bayer, halftone, blue noise,
  noise), palette and ink/paper pair dithering, attribute-cell dithering for
  any cell size, legacy indexed/nibble/two-colour/cell dithers, and the new
  engine with error diffusion and Riemersma.
- Nibble packing.
- Generic old `libzxntools` helpers: allocation, PAM/PBM/PPM/PGM readers and
  writers, palette files, `rgb2index`, `palix`, `decimate` and distance
  functions.
- Version data and functions: `retro_image_version`, `retro_version_info`
  and `libretroimagever`, plus `RETROIMAGE_VERSION*` macros.

Screen file formats and platform screen memory layouts are not part of this
library. Each platform library owns its serializers and special layouts. This
library provides the common image, palette, dither and simple byte packing
operations that they use.

## Build and test

```sh
make
make test
```

This builds `libretroimage.a` and `libretroimage.so`. The public header is
`retroimage.h`. See [../API.md](../API.md) for the full function reference.

`libzxnimage` requires this library. Link both static libraries in this order:

```sh
cc app.c -Ilibretroimage -Ilibzxnimage \
    libzxnimage/libzxnimage.a libretroimage/libretroimage.a -lm
```

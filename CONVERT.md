# Screen converter commands

Convert images between PPM and ZX Spectrum / TS2068 / ZX Spectrum Next screen
formats. These commands use `libzxnimage` and its required `libretroimage`
library.

## Build

```sh
make -C ppmtoscr
```

The top-level `make` builds all commands together. The build uses netpbm
when it is available; set `USE_NETPBM=0` to use the built-in reader. Each
command has its own source file in its directory and its own executable. The shared converter engine is part of `libzxnimage`
(`libzxnimage/conv.h`). The commands link both `libzxnimage` and
`libretroimage`. They do not use symlinks.

## Commands

| Direction | Commands |
| --- | --- |
| PPM to screen | `ppmtoscr`, `ppmtoshc`, `ppmtomlt`, `ppmtomc`, `ppmtoshr`, `ppmtosl2`, `ppmtoslr`, `ppmtorad`, `pptonxi` |
| Screen to PPM | `scrtoppm`, `shctoppm`, `mltoppm`, `mctoppm`, `shrtoppm`, `sl2toppm`, `slrtoppm`, `radtoppm`, `nxitoppm` |

Each command has a fixed format and direction. It accepts only the options
that apply to that format and direction. Run `<command> --help` for its option
list.

Usage:

```sh
command [options] input
command [options] input output
```

The output goes to standard output if `-o` is not given and no second input
file name is given.

## Formats

| Format | Size | Data |
| --- | --- | --- |
| `scr` | 256x192 | 6,144 B interleaved bitmap + 768 B attributes (8x8 cells) |
| `shc` | 256x192 | 6,144 B interleaved bitmap + 6,144 B interleaved attributes (8x1 cells) |
| `mlt` | 256x192 | 6,144 B interleaved bitmap + 6,144 B linear attributes (8x1 cells) |
| `mc` | 256x192 | 6,144 B linear bitmap + 6,144 B linear attributes (8x1 cells) |
| `shr` | 512x192 | 12,288 B two-page bitmap, optional 1 B attribute |
| `nxi` | 256x192 | 49,152 B indexed pixels, palette prefix by default |
| `sl2` | 256x192 / 320x256 / 640x256 | indexed pixels, palette suffix by default |
| `slr` | 128x96 | 12,288 B indexed pixels, palette suffix by default |
| `rad` | 128x96 | 6,144 B nibble-packed pixels, palette suffix by default |

Use `-2`, `-3` or `-6` to select the SL2 resolution.

The encoder does not scale the input image. It uses the upper left corner of
the input image, crops any extra rows or columns, and fills missing area with
black. Scale the image first with a netpbm tool or ImageMagick. For `shr` and
`sl2 -6`, `--double` skips every other input line; use it when the input image
has double the vertical resolution (`512x384` for `shr`, `640x512` for `sl2
-6`).

## Palette and mode options

- `-o, --output PATH`: output file (default: stdout)
- `-p, --palette PATH`: load an external palette file (text RGB lines, raw
  8-bit, raw 9-bit or raw RGBA `.pal`)
- `-P, --pal-out PATH`: write the used palette
- `-I, --img-out PATH`: write a preview PPM for encode
- `-8` / `-9`: 8-bit or 9-bit palette entries (default 8-bit)
- `-U, --ulaplus`: ULA+ mode for attribute formats
- `-u, --ulanext`: ULANext mode for attribute formats
- `-i N`, `-a N`: ULANext ink and paper color counts
- `--no-pal-append`: do not write the palette suffix for `sl2`, `slr` or `rad`
- `--no-nxi-pal-prefix`: do not write the palette prefix for `nxi`
- `--double`: skip every other input line. Valid for `shr` and the 640x256
  `sl2` mode. `ppmtoshr` also accepts `-2`.

The attribute formats (`scr`, `shc`, `mlt`, `mc`) append a ULA+ palette block
or a ULANext extension when `-U` or `-u` is used. The decoder reads these
blocks and also reads palettes stored in `nxi`, `sl2`, `slr` and `rad` files.
Without palette data, the decoder uses the classic 16 colors or the default
8-bit grid palette.

## Palette selection and dithering

- `--pal-method auto|kmeans|cube` (default `auto`)
- `--ulanext-method auto|pair|pixel|independent|paper`
- `--pal-metric oklab|linear|rgb`
- `--pal-beta X`, `--pal-weight-power X`, `--pal-seed N`
- `--pal-pixel-iters N`, `--pal-paper-shortlist N`
- `--no-paper-exhaustive`, `--no-pal-assign`
- `--pal-bank-weight-power X`, `--pal-bank-min-share X`
- `--perceptual`
- `-D, --dither MODE`: any `libzxnimage` dither name or alias: `none`,
  `bayer`, `bayer2/4/8/16`, `halftone4`, `bluenoise`, `noise`,
  `floyd-steinberg`, `jarvis`, `stucki`, `burkes`, `sierra`, `sierra2`,
  `sierra-lite`, `atkinson`, `riemersma`
- `-N -B -F -J -S -A -O -R`: dither shortcuts (`none`, `bayer`,
  `floyd-steinberg`, `jarvis`, `stucki`, `atkinson`, `bayer`, `noise`)
- `-b, --bayer-size N`: Bayer matrix size (2, 4, 8, 16)
- `-c, --err-clamp VAL`: error clamp, 0-255 units
- `--dither-gamma`: mix in gamma-encoded sRGB
- `--dither-strength X`: threshold or diffusion strength, 0..2
- `--dither-clamp X`: mixing-space error clamp
- `--dither-seed N`: random seed
- `-v, --verbose`, `-V, --version`, `-h, --help`

`--version` prints the command version and the run-time versions of
`libretroimage` and `libzxnimage`.

Run a command with `--help` for the full option list.

## Examples

```sh
# PPM to SCR with preview
ppmtoscr -I preview.ppm image.ppm -o image.scr

# SCR back to PPM
scrtoppm image.scr -o image.ppm

# PPM to SHC, with preview
ppmtoshc -I preview.ppm image.ppm -o image.shc

# 320x256 Layer 2 with a 9-bit palette
ppmtosl2 -3 -9 image.ppm -o image.sl2

# Decode any SL2 resolution
sl2toppm image.sl2 -o image.ppm

# NXI without a palette prefix
pptonxi --no-nxi-pal-prefix image.ppm -o image.nxi

# SCR with ULANext and palette extension, then decode
ppmtoscr -u -a 1 image.ppm -o image.scr
scrtoppm image.scr -o image.ppm
```

## Palette tests

```sh
make -C libzxnimage test
```

## Limits

- SHR decode uses the stored attribute byte when present. Without the byte it
  uses black ink on white paper.
- The SHR encoder stores only black and white colors, plus an attribute byte
  when `-U` or `-u` is used.

# ppmtosl2

Convert a PPM image to a ZX Spectrum Next Layer 2 screen file (`.sl2`). It
uses `libzxnimage`.

## Usage

```sh
ppmtosl2 [options] input.ppm [output.sl2]
```

The output goes to standard output if `-o` is not given and there is no
second file name.

Use `-2`, `-3` or `-6` to select the 256x192, 320x256 or 640x256 size. The
image is cropped to the target aspect ratio and resized.

Options: `-2`, `-3`, `-6`, `-o`, `-p/--palette`, `-P/--pal-out`,
`-I/--img-out`, `--pal-method`, dither options (`-D`,
`-N -B -F -J -S -A -O -R`, `-b`, `-c`, `--dither-engine`, `--dither-gamma`,
`--dither-strength`, `--dither-clamp`, `--dither-seed`), palette depth
(`-8`, `-9`), `--no-pal-append`, `-v`, `-V`, `-h`.

The palette is written as a suffix by default. Use `--no-pal-append` to omit
it.

See [../zxnconv/README.md](../zxnconv/README.md) for the full option list,
palette formats and examples.

Run `make -C ppmtosl2` to build.

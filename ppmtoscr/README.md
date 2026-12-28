# ppmtoscr

Convert a PPM image to a ZX Spectrum screen file (`.scr`). It uses
`libzxnimage`.

## Usage

```sh
ppmtoscr [options] input.ppm [output.scr]
```

The output goes to standard output if `-o` is not given and there is no
second file name.

Options: `-o`, `-p/--palette`, `-P/--pal-out`, `-I/--img-out`,
`--pal-method`, `--ulanext-method`, ULA+ (`-U`) and ULANext (`-u`) modes,
dither options (`-D`, `-N -B -F -J -S -A -O -R`, `-b`, `-c`,
`--dither-engine`, `--dither-gamma`, `--dither-strength`, `--dither-clamp`,
`--dither-seed`), palette depth (`-8`, `-9`), `-v`, `-V`, `-h`.

See [../zxnconv/README.md](../zxnconv/README.md) for the full option list,
palette formats and examples.

Run `make -C ppmtoscr` to build. Palette tests: `make -C zxnconv test`.

# sl2toppm

Convert a ZX Spectrum Next Layer 2 screen file (`.sl2`) to a PPM image. It
uses `libzxnimage`.

## Usage

```sh
sl2toppm [options] input.sl2 [output.ppm]
```

The output goes to standard output if `-o` is not given and there is no
second file name.

The decoder finds the 256x192, 320x256 or 640x256 size from the file size and
reads the palette suffix when present. Use `-2`, `-3` or `-6` to force a
size. Use `-p/--palette` to load an external palette file.

Options: `-2`, `-3`, `-6`, `-o`, `-p/--palette`, `-P/--pal-out`, `-8`, `-9`,
`-v`, `-V`, `-h`.

See [../zxnconv/README.md](../zxnconv/README.md) for details.

Run `make -C sl2toppm` to build.

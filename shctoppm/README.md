# shctoppm

Convert a Timex hi-colour screen file (`.shc`) to a PPM image. It uses
`libzxnimage`.

## Usage

```sh
shctoppm [options] input.shc [output.ppm]
```

The output goes to standard output if `-o` is not given and there is no
second file name.

The decoder reads the classic screen and any appended ULA+ palette block or
ULANext extension. Use `-p/--palette` to load an external palette file. Use
`-P/--pal-out` to write the palette used.

Options: `-o`, `-p/--palette`, `-P/--pal-out`, `-8`, `-9`, `-v`, `-V`, `-h`.

See [../zxnconv/README.md](../zxnconv/README.md) for details.

Run `make -C shctoppm` to build.

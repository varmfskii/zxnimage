# Image tools for converting files to and from ZX Spectrum Next file

Version 3.00.00

A set of tools used to complement the netpbm set of image processing
tools with reasonable interoperability with the functions provided by
imagemagick and graphicsmagick.

The tools use a fairly unified set of options to make understanding
them easier and all have builtin help functionality. The expectation
is for the user to process their images with other tools and perform
final conversion from ppm (occasionally pbm) to ZX Spectrum Next
formats using these tools.

Ideally an image passed to these tools will already be using the
Next's 3:3:3 colourspace, already have the correct number of colours,
and already be the right resolution. When this is not true the tools
don't fail, but may not do what you wish.

PPM is not an indexed image format. This is a potential problem when
dealing with a system like the ZX Next that uses indexed colour. The
solution here is that, where indexed colour is necessary, the tools
support the use of a separate palette file and when not passed a
palette file use the default palette of the ZX Spectrum Next.

## Image Tools for ZX Spectrum Next

- fonttotiles - convert 768 byte font files to ZX Spectrum Next tiles
- getpalette - extract palette information from an image
- imagetoasm - convert an image to assembly language source for ZX Next sprites or tiles
- libretroimage library - generic retro image library
- libzxnimage library - ZX Spectrum Next image library, built on libretroimage
- paltoasm - convert a palette file to assembly source code
- paltoppm - convert a palette file to ppm
- pbmtoshr - convert a pbm file to a Timex hi-resolution screen dump
- ppmtoscr - convert a ppm file to a ZX Spectrum screen dump
- ppmtoshc - convert a ppm file to a Times hi-colour screen dump
- ppmtomlt - convert a ppm file to a Timex 8x1 attribute screen dump
- ppmtomc - convert a ppm file to a linear 8x1 attribute screen dump
- ppmtoshr - convert a ppm file to a ZX Spectrum hi-resolution colour dump
- ppmtosl2 - convert a ppm file to a ZX Next layer2 screen dump
- ppmtoslr - convert a ppm file to a ZX Next lo-resolution screen dump
- ppmtorad - convert a ppm file to a ZX Next radistan screen dump
- pptonxi - convert a ppm file to a ZX Next NXI screen dump
- scrtoppm - convert a ZX Spectrum screen dump to a ppm file
- shctoppm - convert a Timex hi-colour screen dump to a ppm file 
- shrtopbm - convert a Timex hi-resolution screen dump to a pbm file
- shrtoppm - convert a ZX Spectrum hi-resolution colour dump to a ppm file
- mltoppm - convert a Timex 8x1 attribute screen dump to a ppm file
- mctoppm - convert a linear 8x1 attribute screen dump to a ppm file
- sl2toppm - convert a ZX Next layer2 screen dump to a ppm file
- slrtoppm - convert a ZX Next lo-resolution screen dump to a ppm file
- radtoppm - convert a ZX Next radistan screen dump to a ppm file
- nxitoppm - convert a ZX Next NXI screen dump to a ppm file

## General Usage

&lt;command&gt; [&lt;options&gt;]  [&lt;infile&gt;]  [&lt;outfile&gt;]

## Common Options

- -h --help    show thie help message
- -i --in      set input file (stdin)
- -o --out     set output file (stdout)
- -V --version get version information for the command and both libraries
- -v --verbose increase verbosity
	
The input file will be one of:

1. file specified by --in
2. first unused command line option
3. standard input

The output file will be one of:

1. file specified by --out
2. first unused command line option if none have been used by input file
3. second unused command line option
4. standard output

## Binaries and releases

Release archives are built by GitHub Actions for these targets:

- Linux x86-64 (static)
- Linux arm64 / aarch64 (static)
- Linux armhf / ARM32, built for ARMv6 hard-float (static; runs on Debian armhf and Raspberry Pi)
- Linux riscv64 (static)
- Linux loongarch64 (static)
- Windows x86-64 and ARM64 (zip with `.exe` files)
- macOS x86-64 and Apple Silicon / arm64

Each archive contains `bin`, `lib`, `include`, `share/man/man1`,
`share/man/man3`, `README.md` and `LICENSE`. The release archives use the
built-in PBM/PGM/PPM/PAM reader and do not need netpbm at run time.

Releases also include Linux packages for x86-64 and aarch64 in these formats:

- Alpine Linux `.apk` (depends on `netpbm`)
- Debian `.deb` (depends on `libnetpbm11`)
- Fedora `.rpm` (depends on `netpbm`)

Package builds for Arch, Alpine, Debian and Fedora use the system netpbm
dependency. On Linux the packaged tools link the versioned shared libraries
`libzxnimage.so.3` and `libretroimage.so.3`.

macOS PowerPC binaries need Apple's PowerPC SDK and a cross toolchain such as
osxcross. The SDK is not redistributable, so it is not part of the automatic
release build. On a PowerPC Mac, build from source with `make`.

## Building

The tools need a C99 compiler, make and libm, and optionally netpbm. `make`
uses system netpbm when its headers and library are found; otherwise it uses
the built-in reader in libretroimage. Set `USE_NETPBM=0` to force the built-in
reader, or `USE_NETPBM=1` to require netpbm. PBM, PGM, PPM and PAM input is
supported in both modes.

Run `make` to build all tools and libraries. Run `make test` to run the tests.

Install with `make install PREFIX=/usr/local`. To stage a package, set
`DESTDIR`, for example `make install PREFIX=/usr DESTDIR=/tmp/stage`.

See `DEPLOYMENT.md` for cross-build commands and release steps.

## Suggestions etc.

Suggestions, complaints, and error reports to varmfskii at gmail dot com


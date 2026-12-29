# Building and releasing zxnimage

zxnimage can use system netpbm or its built-in PBM/PGM/PPM/PAM reader. By
default, `make` uses netpbm when its headers and library are found. Release
archives set `USE_NETPBM=0`, so they are self-contained and need only a C
compiler, `make` and libm.

## Netpbm

`USE_NETPBM=auto` is the default. The build looks for `netpbm-config`,
`pkg-config libnetpbm`, and common header paths. If it finds netpbm, it links
`libnetpbm` and uses `pnm_readpaminit`; otherwise it uses the built-in reader
in `libretroimage`. `USE_NETPBM=0` forces the built-in reader and
`USE_NETPBM=1` fails if netpbm is missing.

Arch and Debian packages use the system netpbm dependency. `PKGBUILD`
depends on `netpbm`, and `debian/control` uses `libnetpbm11-dev`.

## Release targets

`.github/workflows/release.yml` builds these targets:

| Target | Runner | Toolchain | Notes |
| --- | --- | --- | --- |
| `linux-x86_64` | `ubuntu-24.04` | Zig 0.17.0, musl | Static binaries |
| `linux-arm64` | `ubuntu-24.04` | Zig 0.17.0, musl | Static; tested with `qemu-aarch64` |
| `linux-armhf` | `ubuntu-24.04` | Zig 0.17.0, musl, ARMv6 hard-float | Static; runs on Debian armhf and Raspberry Pi; tested with `qemu-arm` |
| `linux-riscv64` | `ubuntu-24.04` | Zig 0.17.0, musl | Static; tested with `qemu-riscv64` |
| `linux-loongarch64` | `ubuntu-24.04` | Zig 0.17.0, musl | Static; tested with `qemu-loongarch64` |
| `windows-x86_64` | `ubuntu-24.04` | Zig 0.17.0, MinGW | Zip with `.exe` files |
| `windows-arm64` | `ubuntu-24.04` | Zig 0.17.0, MinGW | Zip with `.exe` files |
| `macos-x86_64` | `macos-15-intel` | Apple Clang | Native build and tests |
| `macos-arm64` | `macos-15` | Apple Clang | Native build and tests |
| `macos-ppc` | Manual on a PowerPC Mac | GCC 4.0 | Native build and tests; not in GitHub Actions |

The Linux binaries are static musl binaries. They run on Arch Linux (x86-64,
RISC-V and LoongArch ports) and Debian (armhf and arm64) without a matching
glibc or netpbm package.

macOS PowerPC is not in the automatic matrix because the old PowerPC Mac
cannot run a current GitHub Actions runner. On a PowerPC Mac, run:

```sh
sh scripts/build-macos-ppc.sh
```

The script runs the tests with the native shared build, then builds the
release archives with static libraries and writes
`dist/zxnimage-<version>-macos-ppc.tar.gz`. It uses the built-in PAM reader
because this system has no netpbm development files. The build was tested on
Mac OS X 10.5.8 on a PowerPC G5 with GCC 4.0.1.

To run the build on a remote PowerPC Mac over SSH and copy the archive back:

```sh
sh scripts/build-remote.sh gaberdine macos-ppc
```

The helper uses the old `ssh-rsa` algorithms needed by Mac OS X 10.5. It
builds in `/tmp` on the remote machine and runs the tests there.

To cross-build on another host with osxcross and an Apple PowerPC SDK, run:

```sh
PPC_CC=powerpc-apple-darwin9-clang PPC_AR=powerpc-apple-darwin9-ar \
    scripts/build-macos-ppc.sh
```

The cross build skips tests because the host cannot run PowerPC binaries.

Because the GitHub workflow cannot reach the PowerPC Mac, add the PowerPC
archive to the release by hand after building it:

```sh
gh release upload v3.00.00 dist/zxnimage-3.00.00-macos-ppc.tar.gz
```

## Cutting a release

1. Set `Version` in `README.md` and update the version macros in
   `libretroimage/retroimage.h` and `libzxnimage/zxnimage.h`.
2. Update `debian/changelog` and `PKGBUILD` if needed.
3. Commit the changes.
4. Create and push a matching tag:

   ```sh
   git tag v3.00.00
   git push origin v3.00.00
   ```

The Release workflow checks that the tag matches `README.md`, builds and tests
all automatic targets, uploads the archives, and creates a GitHub release with
the archives. You can also run the workflow manually with **Actions** >
**Release** > **Run workflow**. Run it from a tag to publish a release, or
from a branch to build artifacts only. Add the manually built `macos-ppc`
archive after the release exists.

Each archive unpacks to `zxnimage-<version>-<target>/` with this layout:

- `bin/`: the command line tools (`.exe` on Windows)
- `lib/`: `libzxnimage.a`, `libretroimage.a`, and shared libraries when built
- `include/`: public library headers and, for builds without netpbm, the `pam.h` compatibility header
- `share/man/man1/` and `share/man/man3/`: manual pages
- `README.md` and `LICENSE`

To install from a source checkout:

```sh
make
make test
make install PREFIX=/usr/local
```

To stage a package for a different root:

```sh
make install PREFIX=/usr DESTDIR="$PWD/stage"
```

## Manual cross-builds

Zig 0.17.0 can build the Linux and Windows targets on any x86-64 Linux host.
For example:

```sh
make CC="zig cc -target riscv64-linux-musl" AR="zig ar" \
    LDFLAGS="-static" BUILD_SHARED=0 USE_NETPBM=0
make test CC="zig cc -target riscv64-linux-musl" AR="zig ar" \
    LDFLAGS="-static" BUILD_SHARED=0 USE_NETPBM=0 TEST_RUNNER=qemu-riscv64
sh scripts/package-release.sh 3.00.00 linux-riscv64 dist
```

Use `-mcpu=arm1176jzf_s` with `arm-linux-musleabihf` for `linux-armhf`.
Use `x86_64-windows-gnu` or `aarch64-windows-gnu` for Windows. The Windows
build produces PE files without an `.exe` suffix; `package-release.sh` adds
the suffix when it packs the zip.

## Distribution packages

- Arch Linux: `PKGBUILD` supports `x86_64`, `aarch64`, `riscv64` and `loong64`
  and depends on `netpbm`. Build with `makepkg`.
- Debian: `debian/` builds the `zxnimage` package with `dpkg-buildpackage`.
  It builds with `libnetpbm11-dev` and depends on `libnetpbm11-dev` (which
  pulls in `libnetpbm11`).

The CI workflow runs the same build and test matrix for pushes and pull
requests. It also builds and tests the netpbm backend on Ubuntu.

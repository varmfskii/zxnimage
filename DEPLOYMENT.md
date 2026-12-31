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

Distribution packages use the system netpbm dependency. `PKGBUILD` and
`APKBUILD` depend on `netpbm`, `debian/control` builds with
`libnetpbm-dev`, and `zxnimage.spec` uses `netpbm-devel` and `netpbm`.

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

## Distribution packages in releases

The `packages` job in `.github/workflows/release.yml` builds distribution
packages in distro containers for `x86_64` and `aarch64`:

| Format | Image | Release asset | Runtime dependency |
| --- | --- | --- | --- |
| `apk` | `alpine:3.20` | `zxnimage-<version>-r1-<arch>.apk` | `netpbm` |
| `deb` | `debian:bookworm` | `zxnimage_<version>-1_<debarch>.deb` | `libnetpbm11` (from shlibs) |
| `rpm` | `fedora:42` | `zxnimage-<version>-1.fc42.<arch>.rpm` | `netpbm` |

These packages use the system netpbm library, not the built-in reader. On
Linux the tools link the versioned shared libraries `libzxnimage.so.3` and
`libretroimage.so.3`, which are installed in the same package. The
job runs on tags and on manual workflow runs, and the packages are added to
the GitHub release with the archives. To build one package by hand on a host
with Docker, run the script inside the matching image. For example:

```sh
docker run --rm --platform linux/amd64 -v "$PWD:/work" -w /work \
    debian:bookworm sh scripts/package-distro.sh deb 3.00.00 x86_64 dist
```

Use `--platform linux/arm64` with QEMU installed for `aarch64` packages. The
script installs the build tools, builds and tests the package, installs it in
the container, and runs `ppmtoscr -V` as a smoke test.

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

Release archives are untracked files in `dist/`. Do not commit them. Add
them to a release by hand.

Because the GitHub workflow cannot reach the PowerPC Mac, add the PowerPC
archive to the release by hand after building it:

```sh
gh release upload v3.00.00 dist/zxnimage-3.00.00-macos-ppc.tar.gz
```

## C89, C99 and big-endian systems

IRIX, SunOS and Solaris are not in the build matrix yet. The code currently
needs C99 with GNU extensions, and the Makefiles pass `-std=gnu99`. A C89
compiler will reject many parts of the code:

- declarations inside `for` loops (about 520 places) and mixed declarations
  after statements (about 280 places)
- compound literals and designated initializers (`(rgba_t){.p = {...}}`)
- the anonymous union in `rgb_t` in `retroimage.h`
- `<stdint.h>`, `snprintf`, `isfinite`, `cbrt`, `long long`, `ULL` constants,
  `strdup`, `getopt.h` and `%zu`
- `//` comments in a few tools

GCC in GNU89 mode accepts all of these except loop declarations and `//`
comments. A strict vendor C89 compiler will reject more. Each target machine
has a recent GCC installed, so build with GCC and do not use the vendor C
compiler. The likely GCC versions are:

| Machine | GCC | `-std=gnu99` | Notes |
| --- | --- | --- | --- |
| IRIX 6.5.30 | 4.7.1 | Yes | C99 support is complete |
| Solaris 10 | 3.4.x | Yes | C99 support is complete |
| SunOS 4.1.4 | 2.9.5 | No | No C99 mode |

IRIX and Solaris can use `-std=gnu99` as the Makefiles already pass it.
Port these two first. SunOS 4.1.4 is the lowest priority and is unlikely to
have users. GCC 2.9.5 on SunOS 4.1.4 has no C99 mode. It does not accept
compound literals, designated initializers or loop declarations. SunOS
4.1.4 needs a C89 cleanup before it can build, so do it last, or only if
someone asks. GCC 3.4.x accepts the anonymous union in `rgb_t` as a GNU
extension in `gnu99` mode.

The data formats use byte arrays. The old palette endianness bug is fixed. The
packed `.rgba` word is used for whole-pixel copies and verbose hex printing
only, so it does not change the output on big-endian systems.

The machines are likely IRIX 6.5.30 (MIPS), SunOS 4.1.4 (SPARC) and Solaris
10 (SPARC). All three are big-endian.

- IRIX 6.5.30: use GCC 4.7.1 with `-std=gnu99`. Do not try MIPSpro `cc`
  first. First priority.
- Solaris 10: use GCC 3.4.x with `-std=gnu99`, not Sun Studio `cc`.
  Second priority.
- SunOS 4.1.4: GCC 2.9.5 is C89 only. It also needs the C89 cleanup listed
  above. Lowest priority; port only on request.

GCC uses the system C library on these machines. `getopt_long` and
`<getopt.h>` come from GNU libc, not from GCC, so they may still be missing.
`strdup` is POSIX and should be present. The C99 math functions `isfinite`
and `cbrt` also come from the system C library. GCC can often supply
`isfinite` as a built-in, but an old libm on SunOS 4.1.4 or IRIX may lack
`cbrt`. Check the linker output for these symbols.

Before a port, record `uname -a`, the compiler path and version
(`gcc --version`), whether `-std=gnu99` works, and `make` version on each
machine.

## Cutting a release

1. Set `Version` in `README.md` and update the version macros in
   `libretroimage/retroimage.h` and `libzxnimage/zxnimage.h`.
2. Update `debian/changelog`, `PKGBUILD`, `APKBUILD` and `zxnimage.spec` if
   needed. The workflow passes the README version to the apk and rpm builds.
3. Commit the changes.
4. Create and push a matching tag:

   ```sh
   git tag v3.00.00
   git push origin v3.00.00
   ```

The Release workflow checks that the tag matches `README.md`, builds and tests
all automatic targets, builds the Linux packages, uploads the archives and
packages, and creates a GitHub release with them. You can also run the workflow manually with **Actions** >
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
- Alpine Linux: `APKBUILD` depends on `netpbm` and builds with `netpbm-dev`.
  Build with `abuild`.
- Debian: `debian/` builds the `zxnimage` package with `dpkg-buildpackage`.
  It builds with `libnetpbm-dev`; `${shlibs:Depends}` adds `libnetpbm11`.
- Fedora: `zxnimage.spec` builds an RPM with `rpmbuild`. It needs
  `netpbm-devel` to build and `netpbm` to run.

The release workflow builds `apk`, `deb` and `rpm` packages for `x86_64` and
`aarch64` with `scripts/package-distro.sh`.

The CI workflow runs the same build and test matrix for pushes and pull
requests. It also builds and tests the netpbm backend on Ubuntu.

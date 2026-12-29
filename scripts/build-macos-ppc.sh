#!/bin/sh
# Build the macOS PowerPC release archive.
#
# On a real PowerPC Mac this uses the native compiler and runs the tests.
# On another host it cross-builds with an osxcross-style toolchain; the Apple
# PowerPC SDK cannot be redistributed, so install osxcross and the SDK first,
# then set PPC_CC and PPC_AR if the toolchain names differ.
# Example:
#   PPC_CC=powerpc-apple-darwin9-clang PPC_AR=powerpc-apple-darwin9-ar \
#       scripts/build-macos-ppc.sh
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
jobs=${JOBS:-4}

version=$(sed -n 's/^Version \([0-9][0-9.]*\).*$/\1/p' "$root/README.md" | head -n 1)
if [ -z "$version" ]; then
    echo "cannot read version from README.md" >&2
    exit 1
fi

cd "$root"

case "$(uname -s)-$(uname -p 2>/dev/null || uname -m)" in
Darwin-ppc|Darwin-ppc64|Darwin-powerpc)
    echo "building natively on PowerPC Mac OS X" >&2
    make distclean
    make -j"$jobs" USE_NETPBM=0
    make test USE_NETPBM=0
    make distclean
    make -j"$jobs" USE_NETPBM=0 BUILD_SHARED=0
    ;;
*)
    ppc_cc=${PPC_CC:-powerpc-apple-darwin9-clang}
    ppc_ar=${PPC_AR:-powerpc-apple-darwin9-ar}
    ldflags=${PPC_LDFLAGS:--mmacosx-version-min=10.4}

    if ! command -v "$ppc_cc" >/dev/null 2>&1; then
        echo "missing PowerPC compiler: $ppc_cc" >&2
        echo "Run this script on a PowerPC Mac, or install osxcross with a" >&2
        echo "PowerPC SDK and set PPC_CC." >&2
        exit 1
    fi
    if ! command -v "$ppc_ar" >/dev/null 2>&1; then
        echo "missing PowerPC archiver: $ppc_ar" >&2
        echo "Set PPC_AR to the osxcross archiver." >&2
        exit 1
    fi

    make distclean
    make -j"$jobs" CC="$ppc_cc" AR="$ppc_ar" LDFLAGS="$ldflags" BUILD_SHARED=0 USE_NETPBM=0
    ;;
esac

sh scripts/package-release.sh "$version" macos-ppc dist

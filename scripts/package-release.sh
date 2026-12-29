#!/bin/sh
# Build a relocatable release archive from an already-built tree.
# Usage: scripts/package-release.sh <version> <target> [outdir]
set -eu

version=${1:?version is required}
target=${2:?target is required}
outdir=${3:-dist}

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
name="zxnimage-$version-$target"
stage=$(mktemp -d "${TMPDIR:-/tmp}/zxnimage-release.XXXXXX")
trap 'rm -rf "$stage"' EXIT HUP INT TERM

pkg="$stage/$name"
mkdir -p "$pkg/bin" "$pkg/lib" "$pkg/include" \
         "$pkg/share/man/man1" "$pkg/share/man/man3"

tools="fonttotiles getpalette imagetoasm paltoasm paltoppm
pbmtoshr ppmtoscr ppmtoshc ppmtomlt ppmtomc ppmtoshr ppmtosl2
ppmtoslr ppmtorad pptonxi scrtoppm shctoppm shrtopbm
sl2toppm slrtoppm shrtoppm mltoppm mctoppm radtoppm nxitoppm"

for tool in $tools; do
    if [ -f "$root/$tool/$tool.exe" ]; then
        src="$root/$tool/$tool.exe"
    elif [ -f "$root/$tool/$tool" ]; then
        src="$root/$tool/$tool"
    else
        echo "missing built tool: $tool" >&2
        exit 1
    fi
    case "$target" in
        windows-*)
            cp "$src" "$pkg/bin/$tool.exe"
            ;;
        *)
            cp "$src" "$pkg/bin/$tool"
            chmod +x "$pkg/bin/$tool"
            ;;
    esac
done

for lib in libretroimage libzxnimage; do
    cp "$root/$lib/$lib.a" "$pkg/lib/"
    for ext in so dylib; do
        if [ -f "$root/$lib/$lib.$ext" ]; then
            cp "$root/$lib/$lib.$ext" "$pkg/lib/"
        fi
    done
done

cp "$root/libretroimage/retroimage.h" "$pkg/include/"
cp "$root/libzxnimage/zxnimage.h" "$root/libzxnimage/zxntools.h" \
   "$root/libzxnimage/conv.h" "$pkg/include/"
cp "$root/include/pam.h" "$pkg/include/"
cp "$root"/mansrc/*.1 "$pkg/share/man/man1/"
cp "$root"/mansrc/*.3 "$pkg/share/man/man3/"
cp "$root/README.md" "$root/LICENSE" "$pkg/"

mkdir -p "$outdir"
outdir=$(CDPATH= cd -- "$outdir" && pwd)
case "$target" in
    windows-*)
        (cd "$stage" && zip -qr "$outdir/$name.zip" "$name")
        echo "$outdir/$name.zip"
        ;;
    *)
        tar -C "$stage" -czf "$outdir/$name.tar.gz" "$name"
        echo "$outdir/$name.tar.gz"
        ;;
esac

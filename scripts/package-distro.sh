#!/bin/sh
# Build a distribution package inside a matching distro container.
# Usage: scripts/package-distro.sh <apk|deb|rpm> <version> <arch> [outdir]
# <arch> is x86_64 or aarch64. Run this as root inside the container.
set -eu

format=${1:?format is required: apk, deb or rpm}
version=${2:?version is required}
arch=${3:?arch is required: x86_64 or aarch64}
outdir=${4:-dist}

case "$arch" in
    x86_64|aarch64) ;;
    *) echo "unsupported arch: $arch" >&2; exit 1 ;;
esac

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
case "$outdir" in
    /*) ;;
    *) outdir="$root/$outdir" ;;
esac
mkdir -p "$outdir"

machine=$(uname -m)
case "$arch:$machine" in
    x86_64:x86_64|aarch64:aarch64) ;;
    *) echo "container architecture $machine does not match $arch" >&2; exit 1 ;;
esac

work=$(mktemp -d "${TMPDIR:-/tmp}/zxnimage-pkg.XXXXXX")
trap 'rm -rf "$work"' EXIT HUP INT TERM

src="$work/zxnimage-$version"
mkdir -p "$src"
(cd "$root" && tar --exclude=.git --exclude=dist --exclude=.idea -cf - .) \
    | (cd "$src" && tar -xf -)

clean_src() {
    make -C "$src" distclean >/dev/null
}

source_tar() {
    tar -czf "$work/zxnimage-$version.tar.gz" -C "$work" "zxnimage-$version"
}

smoke_test() {
    ppmtoscr -V >/dev/null
}

build_apk() {
    apk add --no-cache abuild build-base netpbm-dev tar gzip >/dev/null
    clean_src
    source_tar
    start="$work/apk"
    mkdir -p "$start" "$work/packages"
    cp "$work/zxnimage-$version.tar.gz" "$start/"
    cp "$root/APKBUILD" "$start/"
    sed -i "s/^pkgver=.*/pkgver=$version/" "$start/APKBUILD"
    cd "$start"
    abuild-keygen -a -n >/dev/null 2>&1 || true
    for key in /root/.abuild/*.rsa.pub; do
        if [ -f "$key" ]; then cp "$key" /etc/apk/keys/; fi
    done
    abuild -F checksum >/dev/null
    abuild -F -r -P "$work/packages" >"$work/abuild.log" 2>&1 || {
        tail -n 60 "$work/abuild.log" >&2
        exit 1
    }
    apkfile=$(find "$work/packages" -name "zxnimage-$version-r*.apk" | head -n 1)
    if [ -z "$apkfile" ]; then
        echo "no apk package was built" >&2
        exit 1
    fi
    out="$outdir/zxnimage-$version-r1-$arch.apk"
    cp "$apkfile" "$out"
    apk add --no-cache --allow-untrusted "$out" >/dev/null
    smoke_test
    echo "$out"
}

build_deb() {
    apt-get update >/dev/null
    apt-get install -y --no-install-recommends \
        build-essential debhelper dpkg-dev libnetpbm-dev >/dev/null
    clean_src
    cd "$src"
    debversion=$(dpkg-parsechangelog -S Version)
    case "$debversion" in
        "$version"-*) ;;
        *) echo "debian/changelog version $debversion does not match $version" >&2; exit 1 ;;
    esac
    debarch=$(dpkg-architecture -qDEB_HOST_ARCH)
    dpkg-buildpackage -us -uc -b >"$work/deb.log" 2>&1 || {
        tail -n 60 "$work/deb.log" >&2
        exit 1
    }
    deb="$work/zxnimage_${debversion}_${debarch}.deb"
    if [ ! -f "$deb" ]; then
        echo "missing deb package: $deb" >&2
        exit 1
    fi
    out="$outdir/$(basename "$deb")"
    cp "$deb" "$out"
    dpkg -i "$out" >/dev/null
    smoke_test
    echo "$out"
}

build_rpm() {
    dnf install -y --setopt=install_weak_deps=False \
        rpm-build gcc make netpbm-devel tar gzip >/dev/null
    clean_src
    source_tar
    top="$work/rpmbuild"
    mkdir -p "$top/BUILD" "$top/BUILDROOT" "$top/RPMS" "$top/SOURCES" \
        "$top/SPECS" "$top/SRPMS"
    cp "$work/zxnimage-$version.tar.gz" "$top/SOURCES/"
    rpmbuild -bb "$root/zxnimage.spec" \
        --define "_topdir $top" \
        --define "pkgversion $version" >"$work/rpm.log" 2>&1 || {
        tail -n 60 "$work/rpm.log" >&2
        exit 1
    }
    rpmfile=$(find "$top/RPMS" -name "zxnimage-$version-*.rpm" | head -n 1)
    if [ -z "$rpmfile" ]; then
        echo "no rpm package was built" >&2
        exit 1
    fi
    out="$outdir/$(basename "$rpmfile")"
    cp "$rpmfile" "$out"
    dnf install -y --setopt=install_weak_deps=False "$out" >/dev/null
    smoke_test
    echo "$out"
}

case "$format" in
    apk) build_apk ;;
    deb) build_deb ;;
    rpm) build_rpm ;;
    *) echo "unsupported format: $format" >&2; exit 1 ;;
esac

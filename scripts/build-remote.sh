#!/bin/sh
# Build a release archive on a remote machine over SSH.
# Usage: scripts/build-remote.sh <ssh-host> <target> [outdir]
# Supported targets: macos-ppc
set -eu

host=${1:?ssh host is required}
target=${2:?target is required}
outdir=${3:-dist}

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
version=$(sed -n 's/^Version \([0-9][0-9.]*\).*$/\1/p' "$root/README.md" | head -n 1)
if [ -z "$version" ]; then
    echo "cannot read version from README.md" >&2
    exit 1
fi

case "$target" in
    macos-ppc)
        remote_script=scripts/build-macos-ppc.sh
        ;;
    *)
        echo "unsupported remote target: $target" >&2
        exit 1
        ;;
esac

# The PowerPC Mac runs OpenSSH 5.2, so allow its RSA key exchange and host key.
ssh_run() {
    ssh -x -o BatchMode=yes -o ConnectTimeout=15 \
        -o ForwardAgent=no -o ForwardX11=no \
        -o PubkeyAcceptedAlgorithms=+ssh-rsa \
        -o HostKeyAlgorithms=+ssh-rsa "$host" "$@"
}

remote_parent=${REMOTE_TMPDIR:-/tmp}
remote_dir="$remote_parent/zxnimage-$target-$$"
name="zxnimage-$version-$target"
tmp_archive=

cleanup() {
    if [ -n "$tmp_archive" ]; then
        rm -f "$tmp_archive"
    fi
}
trap cleanup EXIT HUP INT TERM

echo "copying source to $host:$remote_dir" >&2
tar -C "$root" -cf - \
    --exclude='./.git' --exclude='./.idea' --exclude='./dist' \
    --exclude=build --exclude='*.o' --exclude='*.a' --exclude='*.so' \
    --exclude='*.dylib' . \
    | ssh_run "mkdir -p '$remote_dir' && tar -C '$remote_dir' -xf -"

if ! ssh_run "cd '$remote_dir' && sh '$remote_script'"; then
    echo "remote build failed; source kept at $host:$remote_dir" >&2
    exit 1
fi

mkdir -p "$outdir"
tmp_archive="$outdir/.$name.$$.tar.gz"
ssh_run "cat '$remote_dir/dist/$name.tar.gz'" > "$tmp_archive"
if [ ! -s "$tmp_archive" ]; then
    echo "remote archive is empty or missing" >&2
    exit 1
fi
mv "$tmp_archive" "$outdir/$name.tar.gz"
tmp_archive=
ssh_run "rm -rf '$remote_dir'"

echo "$outdir/$name.tar.gz"

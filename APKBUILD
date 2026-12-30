pkgname=zxnimage
pkgver=3.00.00
pkgrel=1
pkgdesc="Image tools for converting to and from ZX Spectrum Next formats"
url="https://github.com/varmfskii/zxnimage"
arch="all"
license="GPL-3.0-or-later"
depends="netpbm"
makedepends="netpbm-dev"
source="$pkgname-$pkgver.tar.gz"
sha512sums=""
builddir="$srcdir/$pkgname-$pkgver"

build() {
	cd "$builddir"
	make -j"$(nproc)" USE_NETPBM=1
}

check() {
	cd "$builddir"
	make test USE_NETPBM=1
}

package() {
	cd "$builddir"
	make install PREFIX=/usr LIBDIR=/usr/lib DESTDIR="$pkgdir" USE_NETPBM=1
	gzip -9 "$pkgdir"/usr/share/man/man1/* "$pkgdir"/usr/share/man/man3/*
}

pkgname=zxnimage
pkgver=3.00.00
pkgrel=1
arch=('x86_64' 'aarch64' 'riscv64' 'loong64')
url=https://github.com/varmfskii/zxnimage
pkgdesc='Image tools for converting to and from ZX Spectrum Next formats'
license=('GPL-3.0-or-later')
depends=('netpbm')
source=("zxnimage::git+https://github.com/varmfskii/zxnimage")
md5sums=('SKIP')

pkgver() {
    cd "$pkgname"
    sed -n 's/^Version \([0-9][0-9.]*\).*$/\1/p' README.md | head -n 1
}

build() {
    cd "$srcdir/$pkgname"
    make
}

package() {
    cd "$srcdir/$pkgname"
    make PREFIX=/usr DESTDIR="$pkgdir" install
}

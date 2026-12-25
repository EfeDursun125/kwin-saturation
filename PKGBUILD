pkgname=kwin-saturation
pkgver=1.0.0
pkgrel=4
pkgdesc="KWin saturation boost effect for KDE Plasma 6"
arch=('x86_64')
url="https://github.com/EfeDursun125/kwin-saturation"
license=('GPL-3.0-or-later')
depends=(
    'bash'
    'gcc-libs'
    'glibc'
    'kconfig'
    'kcoreaddons'
    'kwin>=6.6'
    'qt6-base'
    'qt6-svg'
    'qt6-tools'
)
makedepends=(
    'cmake'
    'extra-cmake-modules'
    'git'
    'vulkan-headers'
)

_commit=138e724b3b86c9b6cbf0e3789b7c04682bea4967
source=("$pkgname::git+$url.git#commit=$_commit")
sha256sums=('SKIP')
conflicts=('kwin-saturation-git')

build() {
    cmake -B build -S "$srcdir/$pkgname" \
        -DCMAKE_BUILD_TYPE=None \
        -DCMAKE_INSTALL_PREFIX=/usr

    cmake --build build
}

package() {
    DESTDIR="$pkgdir" cmake --install build
}

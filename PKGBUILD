pkgname=kwin-saturation
pkgver=1.0.0
pkgrel=3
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
    'kwin>=6'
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

_commit=c920a60233d7a4a80dd3f6dfe6d59441b6fdbcb7
source=("$pkgname::git+$url.git#commit=$_commit")
sha256sums=('SKIP')
conflicts=('kwin-saturation-git')

prepare() {
    cd "$srcdir/$pkgname"

    # Newer sources make the desktop shortcut optional and skip it for DESTDIR
    # installs (see build()). Older sources create it and update host caches
    # even with DESTDIR set, so strip that step from them.
    grep -q INSTALL_DESKTOP_SHORTCUT CMakeLists.txt && return 0
    local marker='# Copy launcher to User.s Desktop'
    grep -q "^$marker" CMakeLists.txt || return 1
    sed -i "/^$marker/,$ d" CMakeLists.txt
}

build() {
    cmake -B build -S "$srcdir/$pkgname" \
        -DCMAKE_BUILD_TYPE=None \
        -DCMAKE_INSTALL_PREFIX=/usr \
        -DINSTALL_DESKTOP_SHORTCUT=OFF

    cmake --build build
}

package() {
    DESTDIR="$pkgdir" cmake --install build
}

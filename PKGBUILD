pkgname=appbridge
pkgver=0.1.1
pkgrel=1
pkgdesc='KDE-native launcher for independent Android app streaming windows'
arch=('x86_64' 'aarch64')
license=('MIT')
depends=('qt6-base' 'qt6-declarative' 'python' 'kirigami' 'scrcpy>=5.1' 'android-tools')
makedepends=('cmake' 'ninja')
optdepends=('kdeconnect: paired-device discovery' 'qqc2-desktop-style: native Plasma Quick Controls style' 'android-udev: optional USB device rules' 'android-sdk-build-tools: extract Android app launcher icons with aapt2 (AUR)')
# Local source distribution: run makepkg from the extracted AppBridge directory.
source=()
sha256sums=()
build() {
  rm -rf "$srcdir/build"
  cmake -S "$startdir" -B "$srcdir/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DBUILD_TESTING=ON
  cmake --build "$srcdir/build"
}
check() {
  ctest --test-dir "$srcdir/build" --output-on-failure
}
package() {
  DESTDIR="$pkgdir" cmake --install "$srcdir/build"
  install -Dm644 "$startdir/LICENSE" "$pkgdir/usr/share/licenses/$pkgname/LICENSE"
}

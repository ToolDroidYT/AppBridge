pkgname=appbridge
pkgver=0.1.1
pkgrel=1
pkgdesc='Launcher for independent Android app streaming windows on KDE Plasma, GNOME and Wayland compositors'
arch=('x86_64' 'aarch64')
license=('MIT')
depends=('qt6-base' 'qt6-declarative' 'qt6-wayland' 'qqc2-desktop-style' 'python' 'kirigami' 'scrcpy>=5.1' 'android-tools')
makedepends=('cmake' 'ninja')
optdepends=('libdecor: decorated native Wayland windows for scrcpy on GNOME (XWayland fallback without it)'
            'kdeconnect: paired-device info on KDE Plasma'
            'gsconnect: paired-device info on GNOME'
            'android-udev: optional USB device rules'
            'android-sdk-build-tools: extract Android app launcher icons with aapt2 (AUR)')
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

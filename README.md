# AppBridge

Run Android apps in separate, resizable scrcpy windows on KDE Plasma. AppBridge uses ADB; it does not need an emulator or root access.

## Requirements

- Linux with KDE Plasma
- Qt 6.6+, Kirigami, CMake and Ninja
- ADB and scrcpy 5.1+
- Optional: KDE Connect for paired-device information; Android SDK Build Tools (`aapt2`) for app icons

## Build and run

```sh
pnpm run debug
```

Arch package: [download AppBridge 0.1.1 for x86_64](https://github.com/ToolDroidYT/AppBridge/releases/download/v0.1.1/appbridge-0.1.1-1-x86_64.pkg.tar.zst), then install it with:

```sh
sudo pacman -U appbridge-0.1.1-1-x86_64.pkg.tar.zst
```

### Arch Linux development package

The AUR-compatible VCS recipe can be installed directly from this repository until AUR publication:

```sh
sudo pacman -S --needed base-devel git
git clone https://github.com/ToolDroidYT/AppBridge.git
cd AppBridge/packaging/aur/appbridge-git
makepkg -si
```

See [AUR packaging and maintenance](packaging/aur/README.md) for publishing and validation instructions.

## Use

Enable USB or wireless debugging on Android, connect and authorize the device, then select it in AppBridge. Discover installed apps or enter a package name to launch one.

![AppBridge app list and display settings](docs/screenshots/appbridge-app-list.png)
![Multiple Android apps running in separate AppBridge windows](docs/screenshots/appbridge-multiple-scrcpy-windows.png)

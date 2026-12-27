# AppBridge

AppBridge launches Android apps in separate, resizable scrcpy windows on KDE Plasma. It uses ADB and does not require an emulator or Android root.

## Requirements

- Linux with KDE Plasma
- Qt 6.6+, KDE Frameworks 6 Kirigami, CMake and Ninja
- ADB and scrcpy 5.1+
- KDE Connect is optional
- Android SDK Build Tools (`aapt2`) enables real app icons; without it, AppBridge uses generic icons

## Build

With pnpm:

```sh
pnpm run build:debug
pnpm test
pnpm start
```

Build and launch the debug app in one step with `pnpm run debug`.

Or build directly with CMake:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

On Arch or CachyOS, install from the source directory with `makepkg -si`.

## Use

Enable Android Developer options and USB or wireless debugging, connect and authorize the device, then choose it in AppBridge and discover or enter an app package. Each launched app gets its own scrcpy window.

## Screenshots

![Sanitized example of the AppBridge app list and display settings](docs/screenshots/appbridge-app-list.png)

This representative screenshot replaces device details, installed app names, package IDs, and app icons with generic examples.

See [architecture](docs/ARCHITECTURE.md) and [validation notes](docs/VALIDATION.md) for implementation details and test coverage.

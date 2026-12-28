# AppBridge

Run Android apps in separate, resizable scrcpy windows on KDE Plasma, GNOME, Hyprland and other Wayland compositors. AppBridge uses ADB; it does not need an emulator or root access.

## Requirements

- Linux with KDE Plasma, GNOME or a Wayland compositor (Hyprland, sway, niri, …)
- Qt 6.6+, Kirigami, CMake and Ninja
- ADB and scrcpy 5.1+
- Wayland: `qt6-wayland` and `qqc2-desktop-style` (both pulled in by the Arch package)
- Optional: `libdecor` for decorated native Wayland scrcpy windows on GNOME (without it AppBridge uses XWayland when available)
- Optional: KDE Connect (Plasma) or GSConnect (GNOME) for paired-device information; Android SDK Build Tools (`aapt2`) for app icons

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

## Desktop and Wayland support

AppBridge detects the session (`XDG_SESSION_TYPE` / `WAYLAND_DISPLAY`) and desktop (`XDG_CURRENT_DESKTOP`) and adapts scrcpy's window:

| Session | scrcpy window | Paired-device info |
|---|---|---|
| KDE Plasma (Wayland or X11) | Native Wayland when on Wayland, with server-side decorations | KDE Connect |
| GNOME (Wayland) | Native Wayland with libdecor client-side decorations when libdecor is installed; otherwise XWayland (`SDL_VIDEODRIVER=x11`) when `DISPLAY` is available | GSConnect |
| Hyprland, sway, niri, other Wayland compositors | Native Wayland (`SDL_VIDEODRIVER=wayland`), server-side decorations | — |
| X11 desktops | Native X11 (no SDL override) | — |

GNOME's Mutter does not implement server-side Wayland decorations, so scrcpy windows there stay undecorated unless SDL can use libdecor or XWayland. Each session log records which path was chosen. Your own environment variables always take precedence: setting `SDL_VIDEODRIVER` (for example `x11`) disables AppBridge's choice, and `SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR=0` disables libdecor.

AppBridge itself prefers Qt's Wayland platform plugin on Wayland (set `QT_QPA_PLATFORM` to override) and falls back to the desktop Quick Controls style or Qt Fusion when Plasma's style is not installed.

![AppBridge app list and display settings](docs/screenshots/appbridge-app-list.png)
![Multiple Android apps running in separate AppBridge windows](docs/screenshots/appbridge-multiple-scrcpy-windows.png)

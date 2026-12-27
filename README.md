# AppBridge
A KDE Plasma launcher for Android applications streamed in independent, resizable scrcpy windows. The phone runs the actual applications; no emulator, Android container, or root is required.

**Status:** v0.1.1 source prototype. The source and mock tests are supplied, but the development environment used to generate this bundle lacks CMake, Qt 6 headers and a connected Android device. Compilation and end-to-end testing remain to be performed on Plasma.

## Install on CachyOS / Arch

Extract the ZIP, then from the directory containing PKGBUILD:

```fish
sudo pacman -Syu --needed base-devel cmake ninja qt6-base qt6-declarative kirigami qqc2-desktop-style kdeconnect android-tools scrcpy
makepkg -si
appbridge
```

Use the source package above, not a prebuilt binary. The included PKGBUILD builds local sources and runs the mock tests. It is intended for local installation, not direct AUR submission; an AUR release should use a versioned upstream tarball and checksum.

Alternatively, without installing a package:

```fish
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
./build/appbridge
```

Requires Qt 6.6+, KDE Frameworks 6 Kirigami, ADB, scrcpy 5.1+ (5.2 recommended; 5.1 fixed Android 17 secondary-display launching). KDE Connect is optional, as is the Plasma QQC2 style.

## First launch

1. Enable Developer options and Wireless debugging on Android. Connect the desktop and phone to a trusted LAN. Alternatively attach the phone by USB and approve the debugging authorization.
2. Pair the phone with KDE Connect normally if you want paired-device discovery. AppBridge displays reachable paired devices via D-Bus.
3. In AppBridge choose **Wireless debugging**. On the phone choose **Pair device with pairing code**; enter its displayed IP:port and six-digit code in the pairing fields.
4. If ADB doesn't connect automatically, enter the IP:port displayed on the main Wireless debugging screen (different from the pairing port), then **Connect**.
5. Select the authorized device in the ADB device selector. AppBridge selects the sole online device on its first discovery; it won't silently switch an established selection to another device.
6. Select **Discover apps**. Search or include system apps. Click an app to launch; manual package entry is also available.
7. Resize the window normally. Open other apps in other windows; each session has a Stop action and diagnostic log. Closing the launcher stops the processes it owns.

## How streaming works

For Chrome, the equivalent command is:

```fish
scrcpy --serial YOUR_ADB_SERIAL \
  --new-display=1280x800/160 \
  --flex-display \
  --start-app=com.android.chrome \
  --no-vd-system-decorations \
  --display-ime-policy=local \
  --window-title="Chrome (Android)" \
  --no-audio
```

The manager also supplies a unique display name and debug verbosity. It does not use a shell, background shell jobs, force-stop prefixes, global pkill, or adb kill-server. Audio and keep-active are opt-in to reduce resource use and unwanted power changes.

### Session states

- **Starting:** process spawned; waiting for the scrcpy texture initialization log.
- **Running (video initialized):** texture initialization observed. This is a log-based heuristic, not proof that a Wayland window is visible or presenting usable content.
- **Video unconfirmed — process active:** the heuristic was not observed within 35 seconds. The process is kept running; use Stop if no window appeared.
- **Stopping / Stopped:** requested gentle termination, with forced process termination after 2.5 seconds if needed.
- **Closed / Failed:** process exit, with diagnostics retained.

v0.1.1 recognizes hardware-decoder texture logs, including VA-API, and uses GNU stdbuf when present to reduce subprocess log buffering. Startup observation is now advisory, not a termination condition.

Normal scrcpy exit normally destroys its virtual display. An Android-side or driver hang after texture initialization might leave a process alive even when its window is gone. AppBridge cannot reliably inspect other Wayland clients' windows, so use the session's Stop button. If forced termination leaves a remote display temporarily behind, inspect `adb -s SERIAL shell dumpsys display`; disconnect/reconnect that specific device if necessary. AppBridge does not kill unrelated scrcpy processes, Android app processes or the shared ADB server.

Logs are under the Qt application-local data location (normally `~/.local/share/ToolDroid/AppBridge/logs/`), capped to 2 MiB per session with 24,000 characters in the live viewer. Clear finished removes session rows, not saved logs; remove old logs manually if desired.

## Notes and failure modes

- KDE Connect pairing is not ADB authorization. KDE Connect IDs and ADB serials are different namespaces and are **not** matched automatically in this prototype.
- ADB discovery uses the platform-tools server and its mDNS auto-connect support. The UI intentionally requires explicit endpoint entry for manual pairing/connection; no legacy port-5555 toggle, network scanning, or automatically pairing arbitrary hosts.
- Pairing code is submitted via stdin, not the process command line or log. Only use trusted networks, do not expose ADB to the internet, and revoke wireless debugging authorization on Android when no longer needed.
- One managed session per package per ADB serial. Android launch modes can still move an existing activity from the physical display. This is not an independent Android user profile.
- Some apps block secondary displays, secure rendering, or multi-instance activity behavior. There may also be encoder instance limits; stop other streams or lower resolution.
- ADB's output and scrcpy's human-readable app listing are not a stable structured API. Parser tests cover representative output, including wrapped labels; manual package launch is the fallback. The list uses generic theme icons, not actual APK icons.
- No persistent per-app preferences, per-app .desktop shortcuts, tray daemon, or KDE Connect UI modifications are included yet. The installed desktop entry launches AppBridge itself.
- If KDE Connect is missing or its interface changes, ADB streaming still works.

## Diagnose on your ThinkPad

```fish
scrcpy --version
adb devices -l
adb mdns services
busctl --user introspect org.kde.kdeconnect /modules/kdeconnect org.kde.kdeconnect.daemon
busctl --user call org.kde.kdeconnect /modules/kdeconnect org.kde.kdeconnect.daemon devices bb true true
# Replace DEVICE_ID with the KDE Connect ID returned above:
busctl --user get-property org.kde.kdeconnect /modules/kdeconnect/devices/DEVICE_ID org.kde.kdeconnect.device name
# Replace SERIAL with the ADB serial:
scrcpy -s SERIAL --list-apps
adb -s SERIAL shell dumpsys display
```

See [architecture and source references](docs/ARCHITECTURE.md) and [acceptance tests](docs/VALIDATION.md).

# Validation

The source archive includes QtTest tests for version and input validation, ADB device parsing, scrcpy application parsing (including long labels), GSConnect device filtering, session detection (Wayland/X11 and GNOME/Hyprland names), scrcpy window planning for GNOME with and without libdecor/XWayland, explicit `SDL_VIDEODRIVER` overrides, and log-based startup detection, including VA-API texture lines. The mock executable test exercises version checking, single-device selection, app discovery, pairing via stdin, independent process launch, stop, clearing completed sessions, failure exit reporting, and log retrieval. The silent-process case verifies that the observation timeout does not stop a running process.

Run after installing the development dependencies:

```
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

## Hardware acceptance matrix (not run in the generation environment)

| Case | Expected |
|---|---|
| No adb or scrcpy | Clear setup error; Retry setup |
| scrcpy 5.0 or older | Version rejection |
| No KDE Connect service | Informational notice; ADB still works |
| ADB unauthorized or offline | Visible state, app launch unavailable |
| Two authorized devices | Explicit selection; all launch commands use selected serial |
| Wireless pairing code wrong | Failure notice, not logged |
| Wireless pairing valid | Paired; connect using actual connection port if needed |
| List apps | Labels/packages and system classification; manual fallback |
| GNOME Wayland with libdecor | Native Wayland scrcpy windows with client-side title bars; resizable |
| GNOME Wayland without libdecor, XWayland available | scrcpy uses `SDL_VIDEODRIVER=x11`; framed, resizable windows |
| GNOME Wayland without libdecor or XWayland | Native Wayland window may be undecorated; session log explains |
| Hyprland / KDE Wayland without libdecor | Native Wayland scrcpy windows with compositor/server decorations |
| User sets `SDL_VIDEODRIVER` | AppBridge leaves the value untouched |
| Two different apps | Two independently resizable windows |
| Close one scrcpy window | Only that session closes |
| Start app that never produces texture log | Video unconfirmed; process stays active until Stop or exit |
| App exits with error | Failed status and session log |
| Stop one session | Only that process terminated |
| Stop all | Only manager-owned sessions stopped |
| Disconnect phone | Existing sessions should exit or remain manually stoppable; app list invalidated |
| Close launcher | Owned processes stopped; unrelated ADB clients unaffected |
| Resize portrait-to-landscape | App layout adapts if activity supports it |
| Audio enabled | Verify app/device routing and impact on phone audio |

On POCO F7 / HyperOS 4, test Chrome, ArchiveTune, Settings, and Discord with the default 1280x800/160 configuration. Test audio separately and keep-active only if required.

The startup detector observes texture allocation, which may precede a visible window. Compositor window lifecycle integration (KWin, Mutter, Hyprland) is outside this prototype; a post-initialization hang is manually stoppable. The mock tests do not prove real video, audio, device firmware behavior, real GNOME/libdecor windows or KDE Connect/GSConnect D-Bus interoperability.

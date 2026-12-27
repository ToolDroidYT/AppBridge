# Architecture and source review

## Decision: external D-Bus client first

The KDE Connect core maintains remote devices, link providers, packets, and plugins. Desktop UI clients consume a session-bus interface. A new standalone UI can consume that interface without linking KDE Connect's private core library.

Source inspection was based on indexed upstream repository documentation, the KDE 26.12 daemon header listing and KDE 26.08 source mirrors; it is not a complete cloned and audited master checkout.

| Interface | Prototype's use |
|---|---|
| Session-bus service `org.kde.kdeconnect` | Passive service activation and discovery |
| Object `/modules/kdeconnect` | Daemon object |
| Interface `org.kde.kdeconnect.daemon`, `devices(bool,bool)` | Reachable and paired IDs (true,true) |
| Object `/modules/kdeconnect/devices/{id}` | Per-device object |
| Interface `org.kde.kdeconnect.device`, property `name` | Friendly label via Properties.Get |

The backend uses asynchronous QDBus calls with finite timeouts and polls every ten seconds. It does not link KDE Connect's internal library or rely on its generated D-Bus client headers. The user explicitly selects the ADB device, which is independently enumerated using `adb devices -l`. A KDE Connect device list is informational; it isn't a cryptographically verified binding to an ADB endpoint. A future binding should be user-confirmed and invalidated when identities change.

## Data flow

```
Kirigami QML (desktop launcher)
        |
        | QObject properties, invokable actions, signals
        v
Backend (C++ / Qt)
  |                        |                         |
  | QDBus async            | QProcess command        | QProcess per session
  v                        v                         v
kdeconnectd             adb server              scrcpy clients
  |                        |                         |
paired device list      authorization/transport       SDL windows
                           |                         |
                           +-------- Android --------+
                                     Scrcpy server
                                     Virtual displays
```

One active control-plane QProcess handles version probing, discovery, pairing or connection. Independently, each streaming session owns its own QProcess and non-destructive startup observation timer. The timer never stops a client simply because texture logs are missing. GNU stdbuf is used when available to reduce stdout/stderr buffering. The manager sends arguments directly, never through a shell, and tracks each process instance rather than killing by executable name. Process output is collected in a bounded tail and private diagnostic file. Closing the native scrcpy SDL window should exit that client, allowing Qt to observe completion. Stop uses terminate/kill fallback. Closing AppBridge terminates its owned children; a SIGKILL or unexpected system crash cannot guarantee cleanup.

Discovery uses scrcpy's documented --list-apps; it parses launcher labels and packages, with manual package launch as a fallback. Each launch uses --new-display, --flex-display, --start-app, --no-vd-system-decorations, --display-ime-policy=local and --vd-name. The prototype intentionally does not combine --vd-desktop-mode with --no-vd-system-decorations because upstream documents that they are incompatible. It leaves virtual-display destroy-on-close enabled.

## Why not implement a native plugin first?

| | External D-Bus client | Native desktop plugin |
|---|---|---|
| KDE Connect update coupling | D-Bus contract only | Internal C++ API and plugin metadata/ABI |
| Android companion changes | None | Required if new protocol packets/capabilities are needed |
| UI | Independent Kirigami launcher | Changes or extension points in KDE Connect UI |
| Process failures | Isolated launcher process | Need avoid destabilizing kdeconnectd |
| ADB authorization | Explicit | Still explicit |
| Distribution | Independent Arch package | Version-sensitive plugin or KDE Connect fork |
| Recommendation | Phase 1 | Evaluate after proving streaming |

A full cross-device native feature would involve reviewing `KdeConnectPlugin`, plugin factory/metadata, incoming/outgoing packet capabilities, the Android plugin implementation, capability negotiation, and corresponding desktop UI integration. The KDE Connect protocol would be useful for metadata, icons and device coordination; use a streaming subsystem outside the daemon. It cannot by itself grant shell privileges or silently authorize adb. A separate Android app would have different screen-capture/injection restrictions if abandoning adb.

For a more integrated second phase, add a user-confirmed device binding, persistent app catalog with APK icon extraction, .desktop entries that call an AppBridge single-instance service, and a Plasma widget that uses the service. Evaluate an upstream KDE Connect contribution only after measuring real usage and discussing the feature with maintainers.

## Sources reviewed (2026-12-27)

- KDE Connect upstream README and core architecture: https://github.com/KDE/kdeconnect-kde
- KDE daemon (26.12 header listing): https://fossies.org/linux/kdeconnect-kde/core/daemon.h
- Daemon source (devices filtering): https://fossies.org/dox/kdeconnect-kde-26.08.2/daemon_8cpp_source.html
- D-Bus client code: https://fossies.org/dox/kdeconnect-kde-26.08.3/dbusinterfaces_8cpp_source.html
- Device class: https://fossies.org/dox/kdeconnect-kde-26.08.2/device_8h_source.html
- Plugin base class: https://fossies.org/linux/kdeconnect-kde/core/kdeconnectplugin.h
- scrcpy releases: https://github.com/Genymobile/scrcpy/releases
- Virtual displays: https://github.com/Genymobile/scrcpy/blob/master/doc/virtual-display.md
- App launch and discovery: https://github.com/Genymobile/scrcpy/blob/master/doc/device.md
- Android platform-tools documentation: https://developer.android.com/tools/adb
- Arch scrcpy: https://archlinux.org/packages/extra/x86_64/scrcpy/
- Arch Kirigami: https://archlinux.org/packages/extra/x86_64/kirigami/files/
- Representative app list layout (independent parser): https://pkg.go.dev/github.com/DIYgod/pinky/internal/driver/android/scrcpy

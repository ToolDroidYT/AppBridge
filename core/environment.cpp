#include "environment.h"
#include <QFileInfo>
#include <QHash>

namespace Env {
namespace {
constexpr auto kLibdecorLibrary = "libdecor-0.so.0";
constexpr auto kLibdecorLink = "libdecor-0.so";

QStringList defaultLibdecorSearchDirectories() {
    QStringList dirs;
    const auto ldPath = QProcessEnvironment::systemEnvironment().value("LD_LIBRARY_PATH");
    for (const auto &dir : ldPath.split(':', Qt::SkipEmptyParts))
        dirs.append(dir.trimmed());
    dirs << "/usr/lib" << "/usr/lib64" << "/usr/local/lib" << "/usr/local/lib64"
         << "/usr/lib/x86_64-linux-gnu" << "/usr/lib/aarch64-linux-gnu"
         << "/usr/lib/arm-linux-gnueabihf" << "/lib" << "/lib64";
    return dirs;
}

bool hintEnabled(const QString &value) {
    const auto v = value.trimmed().toLower();
    return !(v == "0" || v == "false" || v == "no" || v == "off");
}
}

QString normalizeDesktop(const QString &raw) {
    static const QHash<QString, QString> aliases = {
        {"KDE", "KDE"}, {"PLASMA", "KDE"}, {"PLASMAWAYLAND", "KDE"},
        {"GNOME", "GNOME"}, {"GNOME-CLASSIC", "GNOME"}, {"GNOME-FLASKBACK", "GNOME"},
        {"UBUNTU", "GNOME"}, {"ZORIN", "GNOME"}, {"POP", "GNOME"},
        {"HYPRLAND", "Hyprland"}, {"SWAY", "sway"}, {"NIRI", "niri"},
        {"RIVER", "river"}, {"WESTON", "Weston"}, {"LABWC", "labwc"},
        {"COSMIC", "COSMIC"}, {"X-CINNAMON", "Cinnamon"}, {"MATE", "MATE"},
        {"XFCE", "XFCE"}, {"LXQT", "LXQt"}, {"UNITY", "Unity"}, {"DEEPIN", "Deepin"}
    };
    for (const auto &token : raw.split(':', Qt::SkipEmptyParts)) {
        const auto key = token.trimmed().toUpper();
        if (aliases.contains(key)) return aliases.value(key);
    }
    for (const auto &token : raw.split(':', Qt::SkipEmptyParts)) {
        const auto trimmed = token.trimmed();
        if (!trimmed.isEmpty()) return trimmed;
    }
    return {};
}

Session detectSession() {
    const auto env = QProcessEnvironment::systemEnvironment();
    Session s;
    const auto type = env.value("XDG_SESSION_TYPE").trimmed().toLower();
    if (type == "wayland" || type == "x11") {
        s.type = type;
    } else if (!env.value("WAYLAND_DISPLAY").trimmed().isEmpty()) {
        s.type = "wayland";
    } else if (!env.value("DISPLAY").trimmed().isEmpty()) {
        s.type = "x11";
    } else {
        s.type = "unknown";
    }
    const auto desktop = env.value("XDG_CURRENT_DESKTOP");
    s.desktop = normalizeDesktop(desktop.isEmpty() ? env.value("XDG_SESSION_DESKTOP") : desktop);
    return s;
}

QString formatSession(const Session &session) {
    const auto kind = session.wayland() ? QString("Wayland")
                    : session.type == "x11" ? QString("X11")
                    : QString("Desktop");
    return session.desktop.isEmpty() ? kind : kind + " · " + session.desktop;
}

bool desktopSupportsServerSideDecorations(const Session &session) {
    // GNOME/Ubuntu/Zorin/Pop all normalize to "GNOME"; GNOME Shell's Mutter
    // rejects xdg-decoration. Other common Wayland compositors (KWin,
    // Hyprland, wlroots, COSMIC) either draw server-side frames or leave
    // decorations to the client without hiding the window controls.
    return session.desktop != QLatin1String("GNOME");
}

bool libdecorAvailable(const QStringList &searchDirectories) {
    const auto dirs = searchDirectories.isEmpty() ? defaultLibdecorSearchDirectories() : searchDirectories;
    for (const auto &dir : dirs) {
        const auto base = dir.endsWith('/') ? dir.chopped(1) : dir;
        if (QFileInfo::exists(base + "/" + kLibdecorLibrary) || QFileInfo::exists(base + "/" + kLibdecorLink))
            return true;
    }
    return false;
}

bool xwaylandAvailable() {
    return !QProcessEnvironment::systemEnvironment().value("DISPLAY").trimmed().isEmpty();
}

WindowPlan planScrcpyWindow(const Session &session, bool haveLibdecor, bool haveXWayland) {
    WindowPlan plan;
    auto env = QProcessEnvironment::systemEnvironment();
    if (!session.wayland()) {
        plan.environment = env;
        return plan;
    }
    // An explicit SDL_VIDEODRIVER (e.g. x11 for XWayland) always wins.
    if (env.contains("SDL_VIDEODRIVER")) {
        plan.environment = env;
        plan.summary = QString("AppBridge: keeping user SDL_VIDEODRIVER=%1.\n")
                           .arg(env.value("SDL_VIDEODRIVER"));
        return plan;
    }
    const bool serverDecorations = desktopSupportsServerSideDecorations(session);
    const bool libdecorDisabled = env.contains("SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR") &&
        !hintEnabled(env.value("SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR"));
    const bool needsClientDecorations = !serverDecorations;
    if (needsClientDecorations && !haveLibdecor && !libdecorDisabled && haveXWayland) {
        // XWayland windows are framed by Mutter, so resizing and moving keep
        // working without libdecor installed.
        env.insert("SDL_VIDEODRIVER", "x11");
        plan.environment = env;
        plan.summary = "AppBridge: GNOME has no server-side Wayland window decorations and libdecor was not found; using SDL_VIDEODRIVER=x11 (XWayland) for decorated, resizable windows. Install libdecor for native Wayland windows.\n";
        return plan;
    }
    env.insert("SDL_VIDEODRIVER", "wayland");
    if (needsClientDecorations && !libdecorDisabled && !env.contains("SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR"))
        env.insert("SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR", "1");
    plan.environment = env;
    if (!needsClientDecorations)
        plan.summary = "AppBridge: Wayland session, using SDL_VIDEODRIVER=wayland for native window resizing.\n";
    else if (haveLibdecor && !libdecorDisabled)
        plan.summary = "AppBridge: Wayland session, using SDL_VIDEODRIVER=wayland with libdecor client-side decorations for GNOME.\n";
    else
        plan.summary = "AppBridge: Wayland session, using SDL_VIDEODRIVER=wayland. GNOME has no server-side window decorations and libdecor is unavailable or disabled; install libdecor (or enable XWayland) for decorated windows.\n";
    return plan;
}

WindowPlan planScrcpyWindow(const Session &session) {
    return planScrcpyWindow(session, libdecorAvailable(), xwaylandAvailable());
}

QProcessEnvironment scrcpyProcessEnvironment(const Session &session) {
    return planScrcpyWindow(session).environment;
}
}

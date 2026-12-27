#pragma once
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

namespace Env {
struct Session {
    QString type;    // "wayland", "x11" or "unknown"
    QString desktop; // "KDE", "GNOME", "Hyprland", ... (empty when unknown)
    bool wayland() const { return type == QLatin1String("wayland"); }
};

// How a launched scrcpy client should create its desktop window, plus a
// diagnostic sentence for the session log (empty when nothing is notable).
struct WindowPlan {
    QProcessEnvironment environment;
    QString summary;
};

Session detectSession();
QString normalizeDesktop(const QString &raw);
QString formatSession(const Session &session);

// GNOME's Mutter, unlike KWin, Hyprland and wlroots compositors, does not
// implement server-side xdg-decoration. Its Wayland clients must draw their
// own decorations (libdecor in SDL) or fall back to XWayland.
bool desktopSupportsServerSideDecorations(const Session &session);
bool libdecorAvailable(const QStringList &searchDirectories = {});
bool xwaylandAvailable();

// Inherits the current environment and selects the SDL video driver and
// decoration hints that give scrcpy resizable, movable windows.
WindowPlan planScrcpyWindow(const Session &session);
WindowPlan planScrcpyWindow(const Session &session, bool haveLibdecor, bool haveXWayland);
QProcessEnvironment scrcpyProcessEnvironment(const Session &session);
}

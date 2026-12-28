#include <QApplication>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QIcon>
#include <QProcessEnvironment>
#include "backend.h"
#include "environment.h"

static void configureDesktopEnvironment(const Env::Session &session) {
    const auto env = QProcessEnvironment::systemEnvironment();
    // Prefer the native Wayland Qt platform plugin when the desktop did not
    // select one; xcb remains a fallback for XWayland sessions.
    if (session.wayland() && env.value("QT_QPA_PLATFORM").trimmed().isEmpty())
        qputenv("QT_QPA_PLATFORM", "wayland;xcb");
    // Outside Plasma, QQC2 defaults to the bare Basic style. Use the desktop
    // style when installed, or Qt's built-in Fusion as a portable fallback.
    if (env.value("QT_QUICK_CONTROLS_STYLE").trimmed().isEmpty()) {
        const auto qmlImports = QLibraryInfo::path(QLibraryInfo::Qml2ImportsPath);
        const bool desktopStyle = QFileInfo::exists(qmlImports + "/org/kde/qqc2desktopstyle/private/qmldir");
        qputenv("QT_QUICK_CONTROLS_STYLE", desktopStyle ? "org.kde.desktop" : "Fusion");
    }
}

int main(int argc,char **argv){
    configureDesktopEnvironment(Env::detectSession());
    QApplication app(argc,argv);
    app.setOrganizationName("ToolDroid");
    app.setApplicationName("AppBridge");
    app.setApplicationVersion("0.1.1");
    app.setDesktopFileName("dev.tooldroid.AppBridge");
    app.setWindowIcon(QIcon::fromTheme("dev.tooldroid.AppBridge"));
    Backend backend;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("bridge",&backend);
    engine.load(QUrl("qrc:/qml/Main.qml"));
    if(engine.rootObjects().isEmpty())return 1;
    QTimer::singleShot(0,&backend,&Backend::initialize);
    return app.exec();
}

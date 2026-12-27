#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QIcon>
#include "backend.h"
int main(int argc,char **argv){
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

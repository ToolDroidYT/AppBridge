#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include "backend.h"
#include "environment.h"
#include "parsers.h"

class BackendTest:public QObject{
    Q_OBJECT
    static void restoreEnv(const char *name,const QByteArray &value){
        if(value.isNull())qunsetenv(name);
        else qputenv(name,value);
    }
private slots:
    void parsers(){
        QVERIFY(Parse::supportedVersion("scrcpy 5.1 <https://github.com/Genymobile/scrcpy>"));
        QVERIFY(Parse::supportedVersion("scrcpy 5.2"));
        QVERIFY(!Parse::supportedVersion("scrcpy 5.0.1"));
        QVERIFY(!Parse::supportedVersion("error"));
        QVERIFY(Parse::endpoint("192.168.1.2:37001"));
        QVERIFY(Parse::endpoint("[fd00::1]:1234"));
        QVERIFY(!Parse::endpoint("host:99999"));
        QVERIFY(!Parse::endpoint("--foo:123"));
        QVERIFY(!Parse::package("com.android.chrome; echo bad"));
        QVERIFY(Parse::package("com.android.chrome"));
        auto d=Parse::devices("List of devices attached\nUSB001 device model:POCO_F7\nwireless offline\nother unauthorized\n");
        QCOMPARE(d.size(),3);
        QCOMPARE(d.first().toMap().value("name").toString(),QString("POCO F7"));
        auto apps=Parse::apps("[server] INFO: List of apps:\n * Settings                       com.android.settings\n - Chrome                         com.android.chrome\n - Very long application label over 30 chars\n   com.example.longlabel\n");
        QCOMPARE(apps.size(),3);
        QCOMPARE(apps.first().toMap().value("package").toString(),QString("com.android.chrome"));
        QVERIFY(Parse::firstFrameHint("INFO: Texture: 1280x800"));
        QVERIFY(Parse::firstFrameHint("INFO: Texture (VA-API): 1280x800"));
        QVERIFY(Parse::firstFrameHint("INFO: Texture (VA-API): 1920x1050"));
        QVERIFY(Parse::firstFrameHint("INFO: Texture (D3D11VA): 1280x800"));
        QVERIFY(!Parse::firstFrameHint("INFO: Texture (VA-API): unavailable"));
        QVERIFY(!Parse::firstFrameHint("INFO: Renderer: opengl"));

        // GSConnect GetManagedObjects reply: one reachable device, one offline,
        // one unpaired, and one unrelated interface object.
        auto gs=Parse::gsconnectDeviceNames({
            {{"org.gnome.Shell.Extensions.GSConnect.Device",QVariantMap{{"Connected",true},{"Paired",true},{"Name","Pixel 9"}}}},
            {{"org.gnome.Shell.Extensions.GSConnect.Device",QVariantMap{{"Connected",false},{"Paired",true},{"Name","Offline Phone"}}}},
            {{"org.gnome.Shell.Extensions.GSConnect.Device",QVariantMap{{"Connected",true},{"Paired",false},{"Name","Unpaired"}}}},
            {{"org.freedesktop.DBus.Properties",QVariantMap{{"Name","Not A Device"}}}}
        });
        QCOMPARE(gs,QStringList{"Pixel 9"});
    }
    void environment(){
        const auto oldType=qgetenv("XDG_SESSION_TYPE");
        const auto oldDesktop=qgetenv("XDG_CURRENT_DESKTOP");
        const auto oldWayland=qgetenv("WAYLAND_DISPLAY");
        const auto oldSdl=qgetenv("SDL_VIDEODRIVER");

        qputenv("XDG_SESSION_TYPE","wayland");
        qputenv("XDG_CURRENT_DESKTOP","GNOME");
        qputenv("WAYLAND_DISPLAY","wayland-0");
        qunsetenv("SDL_VIDEODRIVER");
        auto s=Env::detectSession();
        QCOMPARE(s.type,QString("wayland"));
        QCOMPARE(s.desktop,QString("GNOME"));
        QVERIFY(s.wayland());
        QCOMPARE(Env::formatSession(s),QString("Wayland · GNOME"));
        QCOMPARE(Env::scrcpyProcessEnvironment(s).value("SDL_VIDEODRIVER"),QString("wayland"));

        qputenv("XDG_CURRENT_DESKTOP","Hyprland:niri");
        QCOMPARE(Env::detectSession().desktop,QString("Hyprland"));
        qputenv("XDG_CURRENT_DESKTOP","ubuntu:GNOME");
        QCOMPARE(Env::detectSession().desktop,QString("GNOME"));

        // GNOME Wayland has no server-side decorations. libdecor keeps the
        // native Wayland window; otherwise XWayland keeps windows framed.
        qputenv("XDG_CURRENT_DESKTOP","ubuntu:GNOME");
        auto gnome=Env::detectSession();
        QVERIFY(!Env::desktopSupportsServerSideDecorations(gnome));
        auto plan=Env::planScrcpyWindow(gnome,true,true);
        QCOMPARE(plan.environment.value("SDL_VIDEODRIVER"),QString("wayland"));
        QCOMPARE(plan.environment.value("SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR"),QString("1"));
        QVERIFY(plan.summary.contains("libdecor"));
        plan=Env::planScrcpyWindow(gnome,false,true);
        QCOMPARE(plan.environment.value("SDL_VIDEODRIVER"),QString("x11"));
        QVERIFY(plan.summary.contains("XWayland"));
        plan=Env::planScrcpyWindow(gnome,false,false);
        QCOMPARE(plan.environment.value("SDL_VIDEODRIVER"),QString("wayland"));
        QVERIFY(plan.summary.contains("libdecor"));

        // KWin/Hyprland compositors support server-side decorations, so they
        // stay on native Wayland even without libdecor or XWayland.
        qputenv("XDG_CURRENT_DESKTOP","Hyprland");
        auto hypr=Env::detectSession();
        QVERIFY(Env::desktopSupportsServerSideDecorations(hypr));
        plan=Env::planScrcpyWindow(hypr,false,false);
        QCOMPARE(plan.environment.value("SDL_VIDEODRIVER"),QString("wayland"));
        QVERIFY(plan.summary.contains("SDL_VIDEODRIVER=wayland"));

        // libdecor detection checks the supplied library directories.
        QTemporaryDir decorDir;QVERIFY(decorDir.isValid());
        QVERIFY(!Env::libdecorAvailable({decorDir.path()}));
        { QFile lib(decorDir.filePath("libdecor-0.so.0"));QVERIFY(lib.open(QIODevice::WriteOnly)); }
        QVERIFY(Env::libdecorAvailable({decorDir.path()}));

        // Explicit user override takes precedence over the Wayland default.
        qputenv("SDL_VIDEODRIVER","x11");
        QCOMPARE(Env::scrcpyProcessEnvironment(s).value("SDL_VIDEODRIVER"),QString("x11"));
        QCOMPARE(Env::scrcpyProcessEnvironment(gnome).value("SDL_VIDEODRIVER"),QString("x11"));
        QVERIFY(Env::planScrcpyWindow(gnome,false,true).summary.contains("keeping user"));
        qunsetenv("SDL_VIDEODRIVER");

        qputenv("XDG_SESSION_TYPE","x11");
        qputenv("XDG_CURRENT_DESKTOP","KDE");
        qunsetenv("WAYLAND_DISPLAY");
        s=Env::detectSession();
        QCOMPARE(s.type,QString("x11"));
        QCOMPARE(s.desktop,QString("KDE"));
        QVERIFY(!s.wayland());
        QCOMPARE(Env::formatSession(s),QString("X11 · KDE"));
        QVERIFY(!Env::scrcpyProcessEnvironment(s).contains("SDL_VIDEODRIVER"));

        restoreEnv("XDG_SESSION_TYPE",oldType);
        restoreEnv("XDG_CURRENT_DESKTOP",oldDesktop);
        restoreEnv("WAYLAND_DISPLAY",oldWayland);
        restoreEnv("SDL_VIDEODRIVER",oldSdl);
    }
    void mockLifecycle(){
        QTemporaryDir tmp;QVERIFY(tmp.isValid());
        const auto oldType=qgetenv("XDG_SESSION_TYPE");
        const auto oldDesktop=qgetenv("XDG_CURRENT_DESKTOP");
        const auto oldWayland=qgetenv("WAYLAND_DISPLAY");
        const auto oldSdl=qgetenv("SDL_VIDEODRIVER");
        qputenv("XDG_SESSION_TYPE","wayland");
        qputenv("XDG_CURRENT_DESKTOP","Hyprland");
        qputenv("WAYLAND_DISPLAY","wayland-test");
        qunsetenv("SDL_VIDEODRIVER");
        auto oldPath=qgetenv("PATH");qputenv("PATH",tmp.path().toUtf8()+":"+oldPath);
        QStandardPaths::setTestModeEnabled(true);
        auto write=[&](const QString &name,const QByteArray &content){
            QFile f(tmp.filePath(name));if(!f.open(QIODevice::WriteOnly))return false;
            f.write(content);f.close();
            return f.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner);
        };
        QVERIFY(write("adb",R"(#!/bin/sh
case "$1" in
devices) printf 'List of devices attached\nMOCK device model:Mock_Phone\n';;
pair) read -r code; [ "$code" = 123456 ] && echo 'Successfully paired' || exit 1;;
connect) echo "connected to $2";;
*) exit 1;;
esac
)"));
        QVERIFY(write("scrcpy",R"(#!/bin/sh
case "$*" in
*--version*) echo 'scrcpy 5.2';;
*--list-apps*) printf '[server] INFO: List of apps:\n - Chrome                      com.android.chrome\n';;
*--start-app=com.example.fail*) echo 'ERROR: simulated launch failure'; exit 7;;
*--start-app=com.example.silent*) exec sleep 60;;
*--start-app=*)
  [ "$SDL_VIDEODRIVER" = wayland ] || { echo 'ERROR: expected SDL_VIDEODRIVER=wayland'; exit 9; }
  echo 'INFO: Texture (VA-API): 1280x800'; exec sleep 60;;
*) exit 1;;
esac
)"));
        {
            Backend b(nullptr,200);
            b.initialize();
            QTRY_VERIFY_WITH_TIMEOUT(b.ready()&&!b.busy()&&!b.serial().isEmpty(),5000);
            QCOMPARE(b.serial(),QString("MOCK"));
            b.discoverApps();
            QTRY_VERIFY_WITH_TIMEOUT(!b.busy()&&b.apps().size()==1,5000);
            b.pair("127.0.0.1:12345","123456");
            QTRY_VERIFY_WITH_TIMEOUT(!b.busy()&&b.status().startsWith("Paired."),5000);
            b.launch("com.android.chrome","Chrome",1280,800,160,60,false,false);
            QTRY_VERIFY_WITH_TIMEOUT(b.sessions().size()==1&&b.sessions().first().toMap().value("state").toString().startsWith("Running"),5000);
            auto id=b.sessions().first().toMap().value("id").toString();
            b.stop(id);
            QTRY_VERIFY_WITH_TIMEOUT(!b.sessions().first().toMap().value("active").toBool(),5000);
            QCOMPARE(b.sessions().first().toMap().value("state").toString(),QString("Stopped"));
            b.clearFinished();QVERIFY(b.sessions().isEmpty());
            b.launch("com.example.silent","Silent",1280,800,160,60,false,false);
            QTRY_VERIFY_WITH_TIMEOUT(b.sessions().size()==1&&b.sessions().first().toMap().value("state").toString().startsWith("Video unconfirmed"),5000);
            QVERIFY(b.sessions().first().toMap().value("active").toBool());
            b.stop(b.sessions().first().toMap().value("id").toString());
            QTRY_VERIFY_WITH_TIMEOUT(!b.sessions().first().toMap().value("active").toBool(),5000);
            QCOMPARE(b.sessions().first().toMap().value("state").toString(),QString("Stopped"));
            b.clearFinished();
            b.launch("com.example.fail","Fail",1280,800,160,60,false,false);
            QTRY_VERIFY_WITH_TIMEOUT(b.sessions().size()==1&&!b.sessions().first().toMap().value("active").toBool(),5000);
            QCOMPARE(b.sessions().first().toMap().value("state").toString(),QString("Failed (exit 7)"));
            QVERIFY(b.sessionLog(b.sessions().first().toMap().value("id").toString()).contains("simulated launch failure"));
        }
        qputenv("PATH",oldPath);
        restoreEnv("XDG_SESSION_TYPE",oldType);
        restoreEnv("XDG_CURRENT_DESKTOP",oldDesktop);
        restoreEnv("WAYLAND_DISPLAY",oldWayland);
        restoreEnv("SDL_VIDEODRIVER",oldSdl);
    }
};
QTEST_GUILESS_MAIN(BackendTest)
#include "test_backend.moc"

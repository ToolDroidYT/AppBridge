#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QStandardPaths>
#include "backend.h"
#include "parsers.h"

class BackendTest:public QObject{
    Q_OBJECT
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
    }
    void mockLifecycle(){
        QTemporaryDir tmp;QVERIFY(tmp.isValid());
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
*--start-app=*) echo 'INFO: Texture (VA-API): 1280x800'; exec sleep 60;;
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
    }
};
QTEST_GUILESS_MAIN(BackendTest)
#include "test_backend.moc"

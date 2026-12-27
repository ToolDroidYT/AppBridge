#pragma once
#include "environment.h"
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantList>
#include <QQueue>
#include <QHash>
#include <QSet>
#include <QElapsedTimer>
#include <QDBusConnection>
#include <functional>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList apps READ apps NOTIFY appsChanged)
    Q_PROPERTY(QVariantList sessions READ sessions NOTIFY sessionsChanged)
    Q_PROPERTY(QVariantMap appIcons READ appIcons NOTIFY appIconsChanged)
    Q_PROPERTY(QString pairedStatus READ pairedStatus NOTIFY pairedStatusChanged)
    Q_PROPERTY(QString kdeStatus READ pairedStatus NOTIFY pairedStatusChanged)
    Q_PROPERTY(QString sessionLabel READ sessionLabel CONSTANT)
    Q_PROPERTY(QString sessionType READ sessionType CONSTANT)
    Q_PROPERTY(QString desktop READ desktop CONSTANT)
    Q_PROPERTY(bool wayland READ wayland CONSTANT)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString serial READ serial NOTIFY serialChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(QVariantMap preferences READ preferences NOTIFY preferencesChanged)
public:
    explicit Backend(QObject *parent=nullptr, int startupWaitMs=35000);
    ~Backend() override;
    QVariantList devices() const {return m_devices;}
    QVariantList apps() const {return m_apps;}
    QVariantList sessions() const;
    QVariantMap appIcons() const {return m_appIcons;}
    QString pairedStatus() const {return m_pairedStatus;}
    QString kdeStatus() const {return m_pairedStatus;}
    QString sessionLabel() const {return Env::formatSession(m_session);}
    QString sessionType() const {return m_session.type;}
    QString desktop() const {return m_session.desktop;}
    bool wayland() const {return m_session.wayland();}
    QString status() const {return m_status;}
    QString serial() const {return m_serial;}
    bool busy() const {return m_job != nullptr;}
    bool ready() const {return m_ready;}
    QVariantMap preferences() const;
    Q_INVOKABLE void initialize();
    Q_INVOKABLE void refreshDevices();
    Q_INVOKABLE void refreshPairedDevices(bool force=false);
    Q_INVOKABLE void refreshKde() {refreshPairedDevices();}
    Q_INVOKABLE void selectDevice(const QString &serial);
    Q_INVOKABLE void discoverApps();
    Q_INVOKABLE void requestAppIcon(const QString &serial,const QString &package);
    Q_INVOKABLE void savePreference(const QString &key,const QVariant &value);
    Q_INVOKABLE void pair(const QString &endpoint,const QString &code);
    Q_INVOKABLE void connectWireless(const QString &endpoint);
    Q_INVOKABLE void launch(const QString &package,const QString &name,int width,int height,int dpi,int fps,bool audio,bool keepActive);
    Q_INVOKABLE void stop(const QString &id);
    Q_INVOKABLE void stopAll();
    Q_INVOKABLE void clearFinished();
    Q_INVOKABLE QString sessionLog(const QString &id) const;
signals:
    void devicesChanged(); void appsChanged(); void sessionsChanged();
    void appIconsChanged();
    void pairedStatusChanged();
    void statusChanged(); void serialChanged();
    void busyChanged(); void readyChanged();
    void preferencesChanged();
private:
    enum class PairedService { Unknown, None, KDEConnect, GSConnect };
    struct IconRequest { QString serial, package, cachePath, key; };
    struct Session {
        QString id, serial, package, name, state, path, tail;
        QString streamPath;
        qint64 streamOffset=0;
        QProcess *process=nullptr;
        QTimer *watchdog=nullptr;
        QTimer *logPoller=nullptr;
        bool stopping=false, sawFrame=false;
    };
    using Completion=std::function<void(bool,QString)>;
    void run(const QString &program,const QStringList &args,int timeout,Completion completion,const QByteArray &input={});
    void updateStatus(const QString &s);
    void setPairedStatus(const QString &s);
    void probePairedService();
    void queryKdeConnect(const QDBusConnection &bus);
    void queryGsConnect(const QDBusConnection &bus);
    void append(Session *s,const QString &output);
    void readSessionOutput(Session *s,bool drainAll=false);
    void startNextIconFetch();
    void finishIconFetch(QProcess *process,const IconRequest &request,bool success);
    void finishSession(Session *s,int code,QProcess::ExitStatus exit);
    void terminateSession(Session *s);
    bool selectedOnline() const;
    QVariantList m_devices,m_apps;
    QVariantMap m_appIcons;
    QQueue<IconRequest> m_iconQueue;
    QSet<QString> m_iconRequests;
    QProcess *m_iconJob=nullptr;
    QHash<QString,Session*> m_sessions;
    QStringList m_order;
    Env::Session m_session;
    QString m_serial,m_status,m_pairedStatus="Checking paired devices…";
    PairedService m_pairedService=PairedService::Unknown;
    QElapsedTimer m_pairedProbeAt;
    QProcess *m_job=nullptr;
    bool m_ready=false,m_pairedBusy=false,m_closing=false,m_selectedOnce=false;
    QTimer m_poll;
    int m_startupWaitMs;
};

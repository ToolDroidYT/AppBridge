#include "backend.h"
#include "parsers.h"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUuid>
#include <QRegularExpression>
#include <QDateTime>
#include <QCryptographicHash>
#include <QCoreApplication>
#include <QSettings>
#include <QVariantMap>
#include <QUrl>
#include <memory>

Backend::Backend(QObject *parent,int startupWaitMs):QObject(parent),m_startupWaitMs(startupWaitMs) {
    m_session=Env::detectSession();
    m_poll.setInterval(10000);
    connect(&m_poll,&QTimer::timeout,this,[this]{if(!busy()) refreshDevices(); refreshPairedDevices();});
}
Backend::~Backend() {
    m_closing=true; m_poll.stop();
    if(m_job) {m_job->disconnect(this); m_job->kill(); m_job->waitForFinished(1000);}
    const bool keepAppsOnExit=QSettings().value("Preferences/keepAppsOnExit",false).toBool();
    for(auto *s:m_sessions) {
        if(s->process){
            auto *process=s->process;
            process->disconnect(this);
            if(keepAppsOnExit){
                // Keep the existing process and virtual display alive. Its
                // output is file-backed so it does not hold the terminal open.
                process->setParent(nullptr);
                s->process=nullptr;
            }else{
                process->terminate();
                if(!process->waitForFinished(1500)){process->kill();process->waitForFinished(500);}
                delete process;
                s->process=nullptr;
            }
        }
        delete s;
    }
}
void Backend::updateStatus(const QString &s){m_status=s;emit statusChanged();}
QVariantMap Backend::preferences() const{
    QSettings settings;
    const int savedFps=settings.value("Preferences/fps",60).toInt();
    return {
        {"windowWidth",qBound(760,settings.value("Preferences/windowWidth",1040).toInt(),10000)},
        {"windowHeight",qBound(600,settings.value("Preferences/windowHeight",740).toInt(),10000)},
        {"displayWidth",qBound(320,settings.value("Preferences/displayWidth",1280).toInt(),3840)},
        {"displayHeight",qBound(320,settings.value("Preferences/displayHeight",800).toInt(),3840)},
        {"displayDpi",qBound(80,settings.value("Preferences/displayDpi",160).toInt(),480)},
        {"fps",savedFps==30||savedFps==60||savedFps==90||savedFps==120?savedFps:60},
        {"audio",settings.value("Preferences/audio",false).toBool()},
        {"keepActive",settings.value("Preferences/keepActive",false).toBool()},
        {"keepAppsOnExit",settings.value("Preferences/keepAppsOnExit",false).toBool()}
    };
}
void Backend::savePreference(const QString &key,const QVariant &value){
    QSettings settings;
    if(key=="windowWidth")settings.setValue("Preferences/windowWidth",qBound(760,value.toInt(),10000));
    else if(key=="windowHeight")settings.setValue("Preferences/windowHeight",qBound(600,value.toInt(),10000));
    else if(key=="displayWidth")settings.setValue("Preferences/displayWidth",qBound(320,value.toInt(),3840));
    else if(key=="displayHeight")settings.setValue("Preferences/displayHeight",qBound(320,value.toInt(),3840));
    else if(key=="displayDpi")settings.setValue("Preferences/displayDpi",qBound(80,value.toInt(),480));
    else if(key=="fps"){
        const int fps=value.toInt();
        if(fps!=30&&fps!=60&&fps!=90&&fps!=120)return;
        settings.setValue("Preferences/fps",fps);
    }
    else if(key=="audio"||key=="keepActive"||key=="keepAppsOnExit")settings.setValue("Preferences/"+key,value.toBool());
    else return;
    settings.sync();
    emit preferencesChanged();
}
void Backend::initialize(){
    if(busy())return;
    refreshPairedDevices();
    if(QStandardPaths::findExecutable("adb").isEmpty() || QStandardPaths::findExecutable("scrcpy").isEmpty()){
        updateStatus("Install android-tools and scrcpy 5.1 or newer.");return;
    }
    run("scrcpy",{"--version"},5000,[this](bool ok,QString out){
        m_ready=ok&&Parse::supportedVersion(out);emit readyChanged();
        if(!m_ready){updateStatus("scrcpy 5.1+ required. "+out.trimmed());return;}
        updateStatus("Checking ADB devices…");
        refreshDevices();m_poll.start();
    });
}
void Backend::run(const QString &program,const QStringList &args,int timeout,Completion complete,const QByteArray &input){
    if(busy()||m_closing)return;
    auto *p=new QProcess(this);m_job=p;emit busyChanged();
    p->setProcessChannelMode(QProcess::MergedChannels);
    // Device tools can emit output controlled by a connected device. Drain it
    // continuously and cap the retained diagnostic text to avoid unbounded
    // memory growth while preserving enough output for parsing and errors.
    auto output=std::make_shared<QByteArray>();
    constexpr qsizetype outputLimit=1024*1024;
    auto *timer=new QTimer(p);timer->setSingleShot(true);
    auto collect=[p,output,outputLimit]{
        const auto chunk=p->readAll();
        const auto remaining=outputLimit-output->size();
        if(remaining>0)output->append(chunk.constData(),qMin<qsizetype>(remaining,chunk.size()));
    };
    auto finish=[this,p,timer,complete,output,collect](bool ok,QString detail){
        if(m_job!=p)return;
        timer->stop();
        collect();
        auto text=QString::fromUtf8(*output);
        if(!detail.isEmpty()) text=detail+"\n"+text;
        m_job=nullptr;p->deleteLater();emit busyChanged();
        if(!m_closing)complete(ok,text);
    };
    connect(p,&QProcess::readyReadStandardOutput,this,collect);
    connect(p,&QProcess::finished,this,[finish,p](int code,QProcess::ExitStatus status){
        finish(code==0&&status==QProcess::NormalExit&&!p->property("timedOut").toBool(),p->property("timedOut").toBool()?QString("Command timed out"):(code==0?QString():QString("Exit code %1").arg(code)));
    });
    connect(p,&QProcess::errorOccurred,this,[finish,p](QProcess::ProcessError err){
        if(err==QProcess::FailedToStart)finish(false,p->errorString());
    });
    connect(timer,&QTimer::timeout,this,[p]{
        p->setProperty("timedOut",true);
        p->kill();
    });
    connect(p,&QProcess::started,p,[p,input]{
        if(!input.isEmpty())p->write(input);
        p->closeWriteChannel();
    });
    timer->start(timeout);
    p->start(program,args);
}
void Backend::refreshDevices(){
    if(busy()||!m_ready)return;
    run("adb",{"devices","-l"},10000,[this](bool ok,QString out){
        if(!ok){m_devices.clear();m_apps.clear();m_appIcons.clear();m_serial.clear();emit devicesChanged();emit appsChanged();emit appIconsChanged();emit serialChanged();updateStatus("ADB device discovery failed: "+out.trimmed());return;}
        auto previous=m_devices;
        const auto previousSerial=m_serial;
        m_devices=Parse::devices(out);
        if(previous!=m_devices)emit devicesChanged();
        if(!selectedOnline()){
            if(!m_serial.isEmpty()){m_apps.clear();emit appsChanged();}
            QString next;
            QStringList online;
            for(auto &d:m_devices)if(d.toMap().value("state").toString()=="device")online.append(d.toMap().value("serial").toString());
            if(!m_selectedOnce && online.size()==1){next=online.first();m_selectedOnce=true;}
            if(next!=m_serial){m_serial=next;m_appIcons.clear();emit serialChanged();emit appIconsChanged();}
        }
        if(m_serial.isEmpty() && previous!=m_devices)updateStatus("Select an authorized ADB device, or connect USB / Wi-Fi.");
        else if(m_serial.isEmpty() && (m_status.isEmpty() || m_status=="Checking ADB devices…"))updateStatus("No authorized ADB device. Connect USB or pair over Wi-Fi.");
        else if(previous!=m_devices || m_status.isEmpty() || m_status=="Checking ADB devices…")updateStatus("ADB device ready. Discover its applications.");
        if(!m_serial.isEmpty()&&m_serial!=previousSerial)discoverApps();
    });
}
bool Backend::selectedOnline() const{
    for(auto &d:m_devices){auto m=d.toMap();if(m.value("serial").toString()==m_serial&&m.value("state").toString()=="device")return true;}
    return false;
}
void Backend::selectDevice(const QString &serial){
    if(busy()||serial==m_serial)return;
    for(auto &d:m_devices){auto m=d.toMap();if(m.value("serial").toString()==serial&&m.value("state").toString()=="device"){
        m_selectedOnce=true;m_serial=serial;m_apps.clear();m_appIcons.clear();emit serialChanged();emit appsChanged();emit appIconsChanged();updateStatus("Device selected. Discover applications.");discoverApps();return;
    }}
    updateStatus("Select an authorized device.");
}
void Backend::discoverApps(){
    if(busy()||!m_ready||!selectedOnline())return;
    const auto serial=m_serial;
    updateStatus("Reading launchable applications…");
    run("scrcpy",{"--serial",serial,"--list-apps"},45000,[this,serial](bool ok,QString out){
        if(m_serial!=serial)return;
        if(!ok){updateStatus("Application discovery failed: "+out.trimmed().right(1500));return;}
        m_apps=Parse::apps(out);emit appsChanged();
        if(m_apps.isEmpty()) updateStatus("No app list parsed. Enter a package manually; output: "+out.trimmed().right(800));
        else updateStatus(QString("%1 launchable applications found.").arg(m_apps.size()));
    });
}
void Backend::requestAppIcon(const QString &serial,const QString &package){
    if(serial!=m_serial||!selectedOnline()||!Parse::package(package)||m_appIcons.contains(package))return;

    const auto cacheRoot=QStandardPaths::writableLocation(QStandardPaths::CacheLocation)+"/app-icons";
    if(cacheRoot=="/app-icons"||!QDir().mkpath(cacheRoot))return;
    const auto keyBytes=(serial+"\n"+package).toUtf8();
    const auto key=QString::fromLatin1(QCryptographicHash::hash(keyBytes,QCryptographicHash::Sha256).toHex());
    const auto cachePath=cacheRoot+"/"+key+".png";
    if(QFileInfo::exists(cachePath)&&QFileInfo(cachePath).size()>0){
        m_appIcons.insert(package,QUrl::fromLocalFile(cachePath).toString());
        emit appIconsChanged();
        return;
    }
    if(m_iconRequests.contains(key))return;
    m_iconRequests.insert(key);
    m_iconQueue.enqueue(IconRequest{serial,package,cachePath,key});
    startNextIconFetch();
}
void Backend::startNextIconFetch(){
    if(m_iconJob||m_iconQueue.isEmpty())return;
    const auto request=m_iconQueue.dequeue();
    if(request.serial!=m_serial){
        m_iconRequests.remove(request.key);
        startNextIconFetch();
        return;
    }

    QString helper=QStandardPaths::locate(QStandardPaths::GenericDataLocation,"appbridge/fetch_app_icon.py");
    if(helper.isEmpty()){
        const auto developmentPath=QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("../../tools/fetch_app_icon.py");
        helper=QFileInfo(developmentPath).canonicalFilePath();
    }
    const auto python=QStandardPaths::findExecutable("python3");
    if(helper.isEmpty()||python.isEmpty()){
        m_iconRequests.remove(request.key);
        startNextIconFetch();
        return;
    }

    auto *process=new QProcess(this);
    m_iconJob=process;
    connect(process,&QProcess::finished,this,[this,process,request](int code,QProcess::ExitStatus status){
        finishIconFetch(process,request,code==0&&status==QProcess::NormalExit);
    });
    connect(process,&QProcess::errorOccurred,this,[this,process,request](QProcess::ProcessError error){
        if(error==QProcess::FailedToStart)finishIconFetch(process,request,false);
    });
    process->start(python,{helper,request.serial,request.package,request.cachePath});
}
void Backend::finishIconFetch(QProcess *process,const IconRequest &request,bool success){
    if(m_iconJob!=process)return;
    m_iconJob=nullptr;
    if(success&&request.serial==m_serial&&QFileInfo(request.cachePath).size()>0){
        m_appIcons.insert(request.package,QUrl::fromLocalFile(request.cachePath).toString());
        emit appIconsChanged();
    }
    m_iconRequests.remove(request.key);
    process->deleteLater();
    startNextIconFetch();
}
void Backend::pair(const QString &endpoint,const QString &code){
    if(busy()||!m_ready)return;
    if(!Parse::endpoint(endpoint)||!QRegularExpression("^[0-9]{6}$").match(code).hasMatch()){
        updateStatus("Enter the pairing IP:port and six-digit code.");return;
    }
    updateStatus("Pairing with Android…");
    run("adb",{"pair",endpoint},25000,[this](bool ok,QString out){
        if(ok&&out.contains("Successfully paired",Qt::CaseInsensitive))updateStatus("Paired. Use the main Wireless debugging IP:port to connect if ADB does not auto-connect.");
        else updateStatus("Pairing failed or timed out. Check the pairing port, code and network, then retry.");
        // Never display or persist pairing command output.
    },(code+"\n").toUtf8());
}
void Backend::connectWireless(const QString &endpoint){
    if(busy()||!m_ready)return;
    if(!Parse::endpoint(endpoint)){updateStatus("Enter a valid connection IP:port.");return;}
    updateStatus("Connecting over Wi-Fi…");
    run("adb",{"connect",endpoint},15000,[this](bool ok,QString out){
        bool success=ok&&(out.contains("connected to",Qt::CaseInsensitive))&&!out.contains("failed",Qt::CaseInsensitive);
        updateStatus(success?"ADB connected. Refresh the device list.":"Connection failed: "+out.trimmed().right(700));
        if(success)refreshDevices();
    });
}
void Backend::setPairedStatus(const QString &s){
    if(m_pairedStatus==s)return;
    m_pairedStatus=s;emit pairedStatusChanged();
}
void Backend::refreshPairedDevices(bool force){
    if(m_pairedBusy||m_closing)return;
    auto bus=QDBusConnection::sessionBus();
    if(!bus.isConnected()){
        m_pairedService=PairedService::None;
        setPairedStatus("Session D-Bus unavailable (ADB still works).");
        return;
    }
    const bool staleNone=m_pairedService==PairedService::None &&
        (!m_pairedProbeAt.isValid()||m_pairedProbeAt.elapsed()>60000);
    if(force||m_pairedService==PairedService::Unknown||staleNone){
        probePairedService();
        return;
    }
    if(m_pairedService==PairedService::KDEConnect)queryKdeConnect(bus);
    else if(m_pairedService==PairedService::GSConnect)queryGsConnect(bus);
}
void Backend::probePairedService(){
    m_pairedBusy=true;
    auto bus=QDBusConnection::sessionBus();
    auto hasOwner=[this,bus](const QString &service){
        auto msg=QDBusMessage::createMethodCall("org.freedesktop.DBus","/org/freedesktop/DBus","org.freedesktop.DBus","NameHasOwner");
        msg<<service;
        return new QDBusPendingCallWatcher(bus.asyncCall(msg,1500),this);
    };
    // Check service ownership asynchronously so a missing desktop service
    // never blocks the UI. KDE Connect is preferred; GSConnect covers GNOME.
    auto *kde=hasOwner("org.kde.kdeconnect");
    connect(kde,&QDBusPendingCallWatcher::finished,this,[this,bus,kde,hasOwner]{
        kde->deleteLater();
        if(m_closing)return;
        QDBusPendingReply<bool> r=*kde;
        if(!r.isError()&&r.value()){
            m_pairedService=PairedService::KDEConnect;
            m_pairedBusy=false;
            queryKdeConnect(bus);
            return;
        }
        auto *gs=hasOwner("org.gnome.Shell.Extensions.GSConnect");
        connect(gs,&QDBusPendingCallWatcher::finished,this,[this,bus,gs]{
            gs->deleteLater();
            if(m_closing)return;
            QDBusPendingReply<bool> r=*gs;
            m_pairedBusy=false;
            m_pairedProbeAt.start();
            if(!r.isError()&&r.value()){
                m_pairedService=PairedService::GSConnect;
                queryGsConnect(bus);
                return;
            }
            m_pairedService=PairedService::None;
            if(m_session.desktop=="GNOME")setPairedStatus("GSConnect not detected (optional; ADB still works).");
            else if(m_session.desktop=="KDE")setPairedStatus("KDE Connect unavailable (ADB still works).");
            else setPairedStatus("Optional: KDE Connect or GSConnect for paired-device info (ADB still works).");
        });
    });
}
void Backend::queryKdeConnect(const QDBusConnection &bus){
    m_pairedBusy=true;
    auto msg=QDBusMessage::createMethodCall("org.kde.kdeconnect","/modules/kdeconnect","org.kde.kdeconnect.daemon","devices");
    msg<<true<<true;
    auto *watcher=new QDBusPendingCallWatcher(bus.asyncCall(msg,3000),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,watcher,bus]{
        QDBusPendingReply<QStringList> r=*watcher;watcher->deleteLater();
        if(m_closing)return;
        if(r.isError()){
            m_pairedBusy=false;m_pairedService=PairedService::Unknown;m_pairedProbeAt.start();
            setPairedStatus("KDE Connect unavailable (ADB still works).");return;
        }
        auto ids=r.value();
        if(ids.isEmpty()){
            m_pairedBusy=false;setPairedStatus("KDE Connect: no reachable paired devices.");return;
        }
        // Read names asynchronously; KDE IDs are not ADB serials.
        auto names=std::make_shared<QStringList>();
        auto remaining=std::make_shared<int>(ids.size());
        for(const auto &id:ids){
            auto msg=QDBusMessage::createMethodCall("org.kde.kdeconnect","/modules/kdeconnect/devices/"+id,"org.freedesktop.DBus.Properties","Get");
            msg<<"org.kde.kdeconnect.device"<<"name";
            auto *w=new QDBusPendingCallWatcher(bus.asyncCall(msg,3000),this);
            connect(w,&QDBusPendingCallWatcher::finished,this,[this,w,names,remaining,id]{
                QDBusPendingReply<QDBusVariant> reply=*w;w->deleteLater();
                if(m_closing)return;
                names->append(reply.isError()?id:reply.value().variant().toString());
                if(--*remaining==0){m_pairedBusy=false;setPairedStatus("KDE Connect: "+names->join(", "));}
            });
        }
    });
}
void Backend::queryGsConnect(const QDBusConnection &bus){
    m_pairedBusy=true;
    auto msg=QDBusMessage::createMethodCall("org.gnome.Shell.Extensions.GSConnect",
        "/org/gnome/Shell/Extensions/GSConnect",
        "org.freedesktop.DBus.ObjectManager","GetManagedObjects");
    auto *watcher=new QDBusPendingCallWatcher(bus.asyncCall(msg,3000),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,watcher]{
        QDBusPendingReply<> r=*watcher;watcher->deleteLater();
        if(m_closing)return;
        m_pairedBusy=false;
        if(r.isError()||r.reply().arguments().isEmpty()){
            m_pairedService=PairedService::Unknown;m_pairedProbeAt.start();
            setPairedStatus("GSConnect unavailable (ADB still works).");return;
        }
        QList<QVariantMap> objects;
        const QDBusArgument arg=r.reply().arguments().first().value<QDBusArgument>();
        arg.beginMap();
        while(!arg.atEnd()){
            arg.beginMapEntry();
            QDBusObjectPath path;
            QMap<QString,QVariantMap> interfaces;
            arg>>path>>interfaces;
            arg.endMapEntry();
            QVariantMap entry;
            for(auto it=interfaces.cbegin();it!=interfaces.cend();++it)
                entry.insert(it.key(),QVariant::fromValue(it.value()));
            objects.append(entry);
        }
        arg.endMap();
        const auto names=Parse::gsconnectDeviceNames(objects);
        setPairedStatus(names.isEmpty()?"GSConnect: no reachable paired devices."
                                      :"GSConnect: "+names.join(", "));
    });
}
QVariantList Backend::sessions() const{
    QVariantList result;
    for(auto &id:m_order){auto *s=m_sessions.value(id);if(!s)continue;
        result.append(QVariantMap{{"id",id},{"name",s->name},{"package",s->package},{"serial",s->serial},{"state",s->state},{"active",s->process!=nullptr},{"path",s->path}});
    }return result;
}
void Backend::append(Session *s,const QString &out){
    s->tail=(s->tail+out).right(24000);
    QFile file(s->path);
    if(file.open(QIODevice::WriteOnly|QIODevice::Append)){
        file.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner);
        constexpr qint64 logLimit=2*1024*1024;
        const auto remaining=logLimit-file.size();
        if(remaining>0){
            const auto bytes=out.toUtf8();
            file.write(bytes.constData(),qMin<qint64>(remaining,bytes.size()));
        }
    }
    if(!s->stopping&&!s->sawFrame&&Parse::firstFrameHint(s->tail)){
        s->sawFrame=true;s->watchdog->stop();s->state="Running (video initialized)";emit sessionsChanged();
    }
}
void Backend::readSessionOutput(Session *s,bool drainAll){
    QFile file(s->streamPath);
    if(!file.open(QIODevice::ReadOnly)||!file.seek(s->streamOffset))return;
    do{
        const auto chunk=file.read(64*1024);
        if(chunk.isEmpty())break;
        s->streamOffset=file.pos();
        append(s,QString::fromUtf8(chunk));
    }while(drainAll);
}
void Backend::launch(const QString &package,const QString &name,int width,int height,int dpi,int fps,bool audio,bool keepActive){
    if(!m_ready||!selectedOnline()){updateStatus("Select an authorized ADB device before launching.");return;}
    if(!Parse::package(package)||width<320||width>3840||height<320||height>3840||dpi<80||dpi>480||(fps!=30&&fps!=60&&fps!=90&&fps!=120)){
        updateStatus("Invalid package, display size, DPI or frame rate.");return;
    }
    for(auto *s:m_sessions)if(s->process&&s->serial==m_serial&&s->package==package){updateStatus("This app already has a managed session.");return;}
    auto *s=new Session;
    s->id=QUuid::createUuid().toString(QUuid::WithoutBraces);s->name=name.isEmpty()?package:name;s->package=package;s->serial=m_serial;
    s->state="Starting — waiting for video";
    auto dir=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/logs";
    if(!QDir().mkpath(dir)){delete s;updateStatus("Cannot create session log directory.");return;}
    QFile::setPermissions(dir,QFileDevice::ReadOwner|QFileDevice::WriteOwner|QFileDevice::ExeOwner);
    s->path=dir+"/"+s->id+".log";
    s->streamPath=dir+"/"+s->id+".scrcpy.log";
    s->process=new QProcess(this);s->process->setProcessChannelMode(QProcess::MergedChannels);
    const auto windowPlan=Env::planScrcpyWindow(m_session);
    s->process->setProcessEnvironment(windowPlan.environment);
    s->process->setStandardOutputFile(s->streamPath,QIODevice::Append);
    s->watchdog=new QTimer(s->process);s->watchdog->setSingleShot(true);
    s->logPoller=new QTimer(s->process);s->logPoller->setInterval(200);
    auto *p=s->process;
    m_sessions.insert(s->id,s);m_order.prepend(s->id);emit sessionsChanged();
    QStringList args={"--serial",s->serial,QString("--new-display=%1x%2/%3").arg(width).arg(height).arg(dpi),QString("--max-fps=%1").arg(fps),"--flex-display","--start-app="+package,"--no-vd-system-decorations","--display-ime-policy=local","--window-title="+s->name+" (Android)","--vd-name=AppBridge-"+s->id,"--verbosity=debug"};
    if(!audio)args<<"--no-audio";
    if(keepActive)args<<"--keep-active";
    connect(s->logPoller,&QTimer::timeout,this,[this,s]{readSessionOutput(s);});
    connect(p,&QProcess::finished,this,[this,s](int code,QProcess::ExitStatus ex){finishSession(s,code,ex);});
    connect(p,&QProcess::errorOccurred,this,[this,s,p](QProcess::ProcessError err){
        if(err==QProcess::FailedToStart){append(s,p->errorString()+"\n");finishSession(s,-1,QProcess::CrashExit);}
    });
    connect(s->watchdog,&QTimer::timeout,this,[this,s]{
        if(!s->process||s->stopping||s->sawFrame)return;
        // Drain any pending output before declaring initialization unconfirmed.
        readSessionOutput(s,true);
        if(s->sawFrame)return;
        s->state="Video unconfirmed — process active";
        append(s,"\nAppBridge: no texture initialization log received within the startup observation period. Keeping the process active; use Stop if no window appeared.\n");
        emit sessionsChanged();
    });
    append(s,"AppBridge starting "+package+" on "+s->serial+"\n");
    if(!windowPlan.summary.isEmpty())append(s,windowPlan.summary);
    // GNU stdbuf uses exec, so QProcess still supervises the actual client.
    // Without stdbuf, fall back to direct execution; the observation timer is advisory.
    const auto stdbuf=QStandardPaths::findExecutable("stdbuf");
    s->watchdog->start(m_startupWaitMs);
    s->logPoller->start();
    if(stdbuf.isEmpty()){
        p->start("scrcpy",args);
    }else{
        QStringList unbufferedArgs={"-o0","-e0","scrcpy"};
        unbufferedArgs.append(args);
        p->start(stdbuf,unbufferedArgs);
    }
    if(s->process)updateStatus("Launching "+s->name+"…");
}
void Backend::finishSession(Session *s,int code,QProcess::ExitStatus ex){
    auto *p=s->process;if(!p)return;
    readSessionOutput(s,true);s->watchdog->stop();s->logPoller->stop();
    s->state=s->stopping?"Stopped":(ex==QProcess::NormalExit&&code==0?"Closed":QString("Failed (exit %1)").arg(code));
    append(s,"\nAppBridge: "+s->state+"\n");
    p->disconnect(this);p->deleteLater();s->process=nullptr;s->watchdog=nullptr;emit sessionsChanged();
}
void Backend::terminateSession(Session *s){
    if(!s->process||s->stopping)return;
    s->stopping=true;s->watchdog->stop();s->state="Stopping";emit sessionsChanged();
    auto *p=s->process;p->terminate();
    QTimer::singleShot(2500,p,[p]{if(p->state()!=QProcess::NotRunning)p->kill();});
}
void Backend::stop(const QString &id){auto *s=m_sessions.value(id);if(s)terminateSession(s);}
void Backend::stopAll(){for(auto *s:m_sessions)terminateSession(s);}
void Backend::clearFinished(){
    for(auto id:QStringList(m_order)){auto *s=m_sessions.value(id);if(s&&!s->process){m_sessions.remove(id);m_order.removeAll(id);delete s;}}
    emit sessionsChanged();
}
QString Backend::sessionLog(const QString &id)const{auto *s=m_sessions.value(id);return s?s->tail:QString();}

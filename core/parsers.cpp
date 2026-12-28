#include "parsers.h"
#include <QRegularExpression>
#include <QSet>
#include <QVariantMap>
#include <QVersionNumber>
#include <algorithm>
namespace Parse {
bool package(const QString &v) {
    static const QRegularExpression re(R"(^[A-Za-z][A-Za-z0-9_]*(?:\.[A-Za-z][A-Za-z0-9_]*)*$)");
    return re.match(v).hasMatch();
}
bool endpoint(const QString &v) {
    static const QRegularExpression re(R"(^(?:[A-Za-z0-9][A-Za-z0-9.\-]*|\[[0-9A-Fa-f:%._\-]+\]):([0-9]{1,5})$)");
    auto m = re.match(v);
    return m.hasMatch() && m.captured(1).toInt() > 0 && m.captured(1).toInt() <= 65535;
}
bool supportedVersion(const QString &s) {
    auto m = QRegularExpression(R"(\bscrcpy\s+(\d+\.\d+(?:\.\d+)?))").match(s);
    return m.hasMatch() && QVersionNumber::compare(QVersionNumber::fromString(m.captured(1)), QVersionNumber(5,1)) >= 0;
}
QVariantList devices(const QString &s) {
    QVariantList out;
    bool header = false;
    for (auto line : s.split('\n')) {
        line = line.trimmed();
        if (line == "List of devices attached") { header = true; continue; }
        if (!header || line.isEmpty()) continue;
        auto parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (parts.size() < 2 || line.startsWith('*')) continue;
        auto state = parts[1];
        if (state != "device" && state != "offline" && state != "unauthorized" && state != "no" && state != "recovery" && state != "bootloader") continue;
        if (state == "no") state = "no permissions";
        QString name = parts[0];
        for (const auto &p : parts) if (p.startsWith("model:")) { name = p.mid(6); name.replace('_', ' '); }
        out.append(QVariantMap{{"serial",parts[0]},{"name",name},{"state",state},{"label",name+" — "+parts[0]+" ("+state+")"}});
    }
    return out;
}
QVariantList apps(const QString &s) {
    QVariantList out;
    QSet<QString> seen;
    bool listing = false, system = false;
    QString pending;
    auto add = [&](QString name, QString pkg, bool sys) {
        if (!package(pkg) || seen.contains(pkg)) return;
        seen.insert(pkg);
        out.append(QVariantMap{{"name",name.trimmed().isEmpty()?pkg:name.trimmed()},{"package",pkg},{"system",sys}});
    };
    for (auto line : s.split('\n')) {
        line = line.trimmed();
        line.remove(QRegularExpression(R"(^\[server\]\s*(?:INFO:\s*)?)"));
        if (line.contains("List of apps:",Qt::CaseInsensitive)) { listing=true; continue; }
        if (!listing || line.isEmpty()) continue;
        auto row = QRegularExpression(R"(^([*\-])\s+(.+)$)").match(line);
        if (row.hasMatch()) {
            system = row.captured(1) == "*";
            auto content = row.captured(2).trimmed();
            auto split = QRegularExpression(R"(^(.+?)\s+([A-Za-z][A-Za-z0-9_]*(?:\.[A-Za-z][A-Za-z0-9_]*)+)$)").match(content);
            if (split.hasMatch()) { add(split.captured(1),split.captured(2),system); pending.clear(); }
            else pending=content;
        } else if (!pending.isEmpty() && package(line)) {
            add(pending,line,system); pending.clear();
        }
    }
    std::sort(out.begin(),out.end(),[](const QVariant &a,const QVariant &b){
        return QString::localeAwareCompare(a.toMap().value("name").toString(),b.toMap().value("name").toString())<0;
    });
    return out;
}
QStringList gsconnectDeviceNames(const QList<QVariantMap> &objects) {
    QStringList names;
    for (const auto &interfaces : objects) {
        const auto device = interfaces.value("org.gnome.Shell.Extensions.GSConnect.Device").toMap();
        if (device.value("Connected").toBool() && device.value("Paired").toBool()) {
            const auto name = device.value("Name").toString().trimmed();
            if (!name.isEmpty() && !names.contains(name)) names.append(name);
        }
    }
    return names;
}
bool firstFrameHint(const QString &s) {
    static const QRegularExpression re(R"(\bTexture(?:\s*\([^\r\n)]*\))?\s*:\s*\d+\s*x\s*\d+)", QRegularExpression::CaseInsensitiveOption);
    return re.match(s).hasMatch();
}
}

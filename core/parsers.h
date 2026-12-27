#pragma once
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
namespace Parse {
QVariantList devices(const QString &output);
QVariantList apps(const QString &output);
QStringList gsconnectDeviceNames(const QList<QVariantMap> &objects);
bool package(const QString &value);
bool endpoint(const QString &value);
bool supportedVersion(const QString &output);
bool firstFrameHint(const QString &output);
}

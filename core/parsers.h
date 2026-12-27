#pragma once
#include <QString>
#include <QVariantList>
namespace Parse {
QVariantList devices(const QString &output);
QVariantList apps(const QString &output);
bool package(const QString &value);
bool endpoint(const QString &value);
bool supportedVersion(const QString &output);
bool firstFrameHint(const QString &output);
}

#pragma once

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>

namespace StateFile {

inline constexpr qint64 maxBytes = 32 * 1024 * 1024;

inline bool read(const QString& path, QJsonObject& values)
{
    const QFileInfo info(path);
    if (info.isSymLink())
        return false;
    if (!info.exists()) {
        values = {};
        return true;
    }
    QFile file(path);
    if (!info.isFile() || !file.open(QIODevice::ReadOnly))
        return false;
    const QByteArray data = file.read(maxBytes + 1);
    if (data.size() > maxBytes || file.error() != QFileDevice::NoError)
        return false;
    const QJsonDocument document = QJsonDocument::fromJson(data);
    if (!document.isObject())
        return false;
    values = document.object();
    return true;
}

// Merge changes against the latest file so separately opened windows do
// not overwrite state for unrelated games. Preserve malformed files for
// recovery and keep the previous version if an atomic write fails.
template<typename Edit>
bool update(const QString& path, Edit edit)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;

    QLockFile lock(path + QStringLiteral(".lock"));
    if (!lock.tryLock(100))
        return false;

    QJsonObject values;
    if (!read(path, values))
        return false;
    edit(values);

    const QByteArray bytes = QJsonDocument(values).toJson(QJsonDocument::Indented);
    QSaveFile file(path);
    return bytes.size() <= maxBytes && file.open(QIODevice::WriteOnly)
        && file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
        && file.write(bytes) == bytes.size()
        && file.commit();
}

} // namespace StateFile

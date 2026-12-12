#include "Scanner.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>

namespace {

constexpr qint64 configLimit = 4 * 1024 * 1024;

bool readConfig(const QString& path, QJsonObject& config, QString& error)
{
    QFile file(path);
    const QFileInfo info(file);
    if (!info.exists()) {
        error = QStringLiteral("Set up your library by creating %1, then click Refresh.").arg(path);
        return false;
    }
    if (!info.isFile() || !file.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("Cannot read the library configuration at %1.").arg(path);
        return false;
    }

    const QByteArray json = file.read(configLimit + 1);
    if (json.size() > configLimit || file.error() != QFile::NoError) {
        error = QStringLiteral("The library configuration is unreadable or exceeds 4 MiB: %1").arg(path);
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (!document.isObject() || !document.object().value("systems").isArray()) {
        error = QStringLiteral("%1 must be a JSON object with a systems array.").arg(path);
        if (parseError.error != QJsonParseError::NoError)
            error += QLatin1Char(' ') + parseError.errorString();
        return false;
    }
    config = document.object();
    return true;
}

bool readEmulator(const QJsonValue& value, QString& program, QJsonArray& arguments)
{
    if (value.isUndefined() || value.isNull())
        return true;
    if (!value.isObject())
        return false;

    const QJsonObject emulator = value.toObject();
    program = emulator.value("program").toString();
    if (program.trimmed().isEmpty() || program.contains(QChar::Null)
        || program.startsWith(QLatin1String(":/"))
        || program.contains(QLatin1String("{file."))
        || (program.contains(QLatin1Char('/')) && !QDir::isAbsolutePath(program)))
        return false;

    const QJsonValue args = emulator.value("arguments");
    if (args.isUndefined()) {
        arguments = QJsonArray{ QStringLiteral("{file.path}") };
        return true;
    }
    if (!args.isArray())
        return false;

    arguments = args.toArray();
    for (const QJsonValue& arg : arguments) {
        if (!arg.isString() || arg.toString().contains(QChar::Null))
            return false;
    }
    return true;
}

QString gameId(const QString& systemId, const QString& relativePath)
{
    const QByteArray key = systemId.toUtf8() + '\0' + relativePath.toUtf8();
    return QStringLiteral("scan:") + QString::fromLatin1(
        QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex());
}

} // namespace

bool scanLibrary(const QString& configPath, QJsonObject& library, QString& error)
{
    QJsonObject config;
    if (!readConfig(configPath, config, error))
        return false;

    const QDir configDir = QFileInfo(configPath).absoluteDir();
    const QRegularExpression systemIdPattern(QStringLiteral("\\A[a-z0-9][a-z0-9_-]{0,63}\\z"));
    const QRegularExpression extensionPattern(QStringLiteral("\\A[a-z0-9][a-z0-9_+-]{0,31}\\z"));
    QSet<QString> seenSystems;
    QJsonArray collections;
    QJsonArray games;
    const QJsonArray systems = config.value("systems").toArray();
    for (qsizetype i = 0; i < systems.size(); ++i) {
        const QJsonObject system = systems.at(i).toObject();
        const QString id = system.value("id").toString();
        const QString name = system.value("name").toString().trimmed();
        const QString directory = system.value("directory").toString();
        if (!systemIdPattern.match(id).hasMatch() || seenSystems.contains(id)
            || name.isEmpty() || directory.trimmed().isEmpty() || directory.contains(QChar::Null)
            || directory.startsWith(QLatin1String(":/"))) {
            error = QStringLiteral("System %1 needs a unique lower-case id, a name and a directory.").arg(i + 1);
            return false;
        }
        seenSystems.insert(id);

        QSet<QString> extensions;
        const QJsonArray configuredExtensions = system.value("extensions").toArray();
        for (const QJsonValue& item : configuredExtensions) {
            QString extension = item.toString().toLower();
            if (extension.startsWith(QLatin1Char('.')))
                extension.remove(0, 1);
            if (!extensionPattern.match(extension).hasMatch()) {
                error = QStringLiteral("System '%1' lists an invalid file extension.").arg(id);
                return false;
            }
            extensions.insert(extension);
        }
        if (extensions.isEmpty()) {
            error = QStringLiteral("System '%1' needs at least one ROM file extension.").arg(id);
            return false;
        }

        QString program;
        QJsonArray arguments;
        if (!readEmulator(system.value("emulator"), program, arguments)) {
            error = QStringLiteral("System '%1' has an invalid emulator. Use a program name or an absolute program path and an array of argument strings.").arg(id);
            return false;
        }

        const QDir root(QDir::cleanPath(configDir.absoluteFilePath(directory)));
        const QFileInfo rootInfo(root.absolutePath());
        if (!rootInfo.isDir() || !rootInfo.isReadable() || !rootInfo.isExecutable()) {
            error = QStringLiteral("Cannot scan the ROM directory for '%1': %2").arg(id, root.absolutePath());
            return false;
        }

        // Do not follow links out of the selected tree, and do not look inside
        // archives. Each configured extension represents a launchable file.
        QDirIterator iterator(root.absolutePath(), QDir::Files | QDir::NoSymLinks | QDir::Readable,
                              QDirIterator::Subdirectories);
        QList<QFileInfo> files;
        while (iterator.hasNext()) {
            iterator.next();
            const QFileInfo info = iterator.fileInfo();
            if (extensions.contains(info.suffix().toLower()) && info.isFile())
                files.append(info);
        }
        std::sort(files.begin(), files.end(), [](const QFileInfo& left, const QFileInfo& right) {
            return left.filePath() < right.filePath();
        });

        for (const QFileInfo& info : files) {
            const QString relativePath = root.relativeFilePath(info.filePath());
            games.append(QJsonObject{
                { "id", gameId(id, relativePath) },
                { "title", info.completeBaseName() },
                { "collection", id },
                { "file", info.filePath() },
                { "added", info.lastModified().toSecsSinceEpoch() },
                { "launchProgram", program },
                { "launchArguments", arguments }
            });
        }

        collections.append(QJsonObject{
            { "shortname", id }, { "name", name },
            { "abbr", system.value("abbr").toString(id.left(4).toUpper()) },
            { "brand", system.value("brand") }, { "year", system.value("year") },
            { "order", collections.size() }, { "count", files.size() }
        });
    }

    library = QJsonObject{
        { "generated", QDateTime::currentDateTime().toString(Qt::ISODate) },
        { "home", QDir::homePath() },
        { "collections", collections },
        { "games", games }
    };
    return true;
}

#include "Scanner.h"
#include "Artwork.h"
#include "Titles.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QHash>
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

const QStringList& imageSuffixes()
{
    static const QStringList suffixes{ QStringLiteral("png"), QStringLiteral("jpg"),
                                       QStringLiteral("jpeg"), QStringLiteral("webp") };
    return suffixes;
}

// Images in one flat folder, by lower-case base name. PNG wins over the
// other formats when a pack carries both.
using ImageIndex = QHash<QString, QString>;

void indexImages(const QString& directory, ImageIndex& index)
{
    QDirIterator iterator(directory, QDir::Files | QDir::NoSymLinks | QDir::Readable);
    QHash<QString, int> rank;
    while (iterator.hasNext()) {
        iterator.next();
        const QFileInfo info = iterator.fileInfo();
        const int order = imageSuffixes().indexOf(info.suffix().toLower());
        if (order < 0)
            continue;
        const QString key = info.completeBaseName().toLower();
        if (!index.contains(key) || order < rank.value(key)) {
            index.insert(key, info.filePath());
            rank.insert(key, order);
        }
    }
}

// Where artwork for one system might live. A configured folder replaces
// the conventional ones, so a deliberate choice is never second-guessed.
bool artworkFolders(const QJsonValue& configured, const QDir& configDir, const QDir& root,
                    const QStringList& conventional, QStringList& folders)
{
    QStringList candidates;
    if (configured.isString()) {
        candidates << configDir.absoluteFilePath(configured.toString());
    } else if (configured.isArray()) {
        for (const QJsonValue& value : configured.toArray()) {
            if (!value.isString())
                return false;
            candidates << configDir.absoluteFilePath(value.toString());
        }
    } else if (configured.isUndefined() || configured.isNull()) {
        for (const QString& name : conventional)
            candidates << root.absoluteFilePath(name);
    } else {
        return false;
    }
    for (const QString& candidate : candidates) {
        if (candidate.contains(QChar::Null))
            return false;
        const QFileInfo info(QDir::cleanPath(candidate));
        if (info.isDir() && info.isReadable() && !info.isSymLink())
            folders << info.absoluteFilePath();
    }
    return true;
}

QString findImage(const QList<ImageIndex>& indexes, const QStringList& names)
{
    for (const ImageIndex& index : indexes) {
        for (const QString& name : names) {
            const QString path = index.value(name.toLower());
            if (!path.isEmpty() && Artwork::isRasterFile(QFileInfo(path)))
                return path;
        }
    }
    return {};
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

        const QJsonValue titleMode = system.value("titles");
        if (!titleMode.isUndefined() && titleMode != QJsonValue(QStringLiteral("clean"))
            && titleMode != QJsonValue(QStringLiteral("file"))) {
            error = QStringLiteral("System '%1' has an invalid titles setting. Use \"clean\" or \"file\".").arg(id);
            return false;
        }
        const bool cleanTitles = titleMode.toString(QStringLiteral("clean")) == QLatin1String("clean");

        QStringList coverFolders, shotFolders;
        if (!artworkFolders(system.value("covers"), configDir, root,
                            { QStringLiteral("covers"), QStringLiteral("media/covers"),
                              QStringLiteral("media/box2dfront"), QStringLiteral("boxart"),
                              QStringLiteral("Named_Boxarts") }, coverFolders)
            || !artworkFolders(system.value("screenshots"), configDir, root,
                               { QStringLiteral("screenshots"), QStringLiteral("media/screenshots"),
                                 QStringLiteral("snaps"), QStringLiteral("Named_Snaps") }, shotFolders)) {
            error = QStringLiteral("System '%1' lists invalid artwork folders. Use a path or an array of paths.").arg(id);
            return false;
        }
        QList<ImageIndex> coverIndexes, shotIndexes;
        for (const QString& folder : coverFolders) {
            coverIndexes.append(ImageIndex());
            indexImages(folder, coverIndexes.last());
        }
        for (const QString& folder : shotFolders) {
            shotIndexes.append(ImageIndex());
            indexImages(folder, shotIndexes.last());
        }

        // Do not follow links out of the selected tree, and do not look inside
        // archives. Each configured extension represents a launchable file.
        // Images found on the way may be covers saved beside their game.
        QDirIterator iterator(root.absolutePath(), QDir::Files | QDir::NoSymLinks | QDir::Readable,
                              QDirIterator::Subdirectories);
        QList<QFileInfo> files;
        QHash<QString, ImageIndex> beside;
        while (iterator.hasNext()) {
            iterator.next();
            const QFileInfo info = iterator.fileInfo();
            const QString suffix = info.suffix().toLower();
            if (extensions.contains(suffix) && info.isFile())
                files.append(info);
            else if (imageSuffixes().contains(suffix))
                beside[info.absolutePath()].insert(info.completeBaseName().toLower(), info.filePath());
        }
        std::sort(files.begin(), files.end(), [](const QFileInfo& left, const QFileInfo& right) {
            return left.filePath() < right.filePath();
        });

        int covered = 0;
        for (const QFileInfo& info : files) {
            const QString relativePath = root.relativeFilePath(info.filePath());
            const QString base = info.completeBaseName();
            QJsonObject game{
                { "id", gameId(id, relativePath) },
                { "title", base },
                { "collection", id },
                { "file", info.filePath() },
                { "added", info.lastModified().toSecsSinceEpoch() },
                { "launchProgram", program },
                { "launchArguments", arguments }
            };
            QStringList names{ base, Titles::thumbnailName(base) };
            if (cleanTitles) {
                const Titles::Clean clean = Titles::fromFileName(base);
                game.insert("title", clean.title);
                game.insert("sortTitle", clean.sortTitle);
                game.insert("tags", QJsonArray::fromStringList(clean.tags));
                names << clean.title << Titles::thumbnailName(clean.title);
            }
            names.removeDuplicates();

            QList<ImageIndex> coverSources{ beside.value(info.absolutePath()) };
            coverSources.append(coverIndexes);
            const QString cover = findImage(coverSources, names);
            const QString shot = findImage(shotIndexes, names);
            QJsonObject assets;
            if (!cover.isEmpty()) {
                assets.insert("boxFront", cover);
                ++covered;
            }
            if (!shot.isEmpty())
                assets.insert("screenshots", QJsonArray{ shot });
            if (!assets.isEmpty())
                game.insert("assets", assets);
            games.append(game);
        }

        collections.append(QJsonObject{
            { "shortname", id }, { "name", name },
            { "abbr", system.value("abbr").toString(id.left(4).toUpper()) },
            { "brand", system.value("brand") }, { "year", system.value("year") },
            { "order", collections.size() }, { "count", files.size() },
            { "directory", root.absolutePath() }, { "program", program },
            { "covers", covered }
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

#include "Library.h"
#include "Artwork.h"
#include "Game.h"
#include "Collection.h"
#include "Launcher.h"
#include "Scanner.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSet>
#include <QUrl>
#include <QtConcurrentRun>
#include <utility>

namespace {

bool readExport(const QString& path, QJsonObject& root, QString& error)
{
    QFile file(path);
    if (!QFileInfo(file).isFile() || !file.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("Cannot read the imported library at %1.").arg(path);
        return false;
    }

    constexpr qint64 exportLimit = 64 * 1024 * 1024;
    const QByteArray bytes = file.read(exportLimit + 1);
    if (bytes.size() > exportLimit || file.error() != QFile::NoError) {
        error = QStringLiteral("The imported library is unreadable or exceeds 64 MiB: %1").arg(path);
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &parseError);
    root = document.object();
    if (!root.value("collections").isArray() || !root.value("games").isArray()) {
        error = QStringLiteral("%1 must be a JSON object with collections and games arrays.").arg(path);
        if (parseError.error != QJsonParseError::NoError)
            error += QLatin1Char(' ') + parseError.errorString();
        return false;
    }
    return true;
}

QString localPath(QString path, const QDir& base)
{
    if (path.startsWith(QStringLiteral("file:"), Qt::CaseInsensitive)) {
        const QUrl url(path, QUrl::StrictMode);
        if (!url.isValid() || !url.isLocalFile() || !url.host().isEmpty()
            || url.hasFragment() || url.hasQuery())
            return {};
        path = url.toLocalFile();
    } else if (path.contains(QLatin1String("://")) && !QDir::isAbsolutePath(path)) {
        return {};
    }
    if (path.trimmed().isEmpty() || path.contains(QChar::Null) || path.startsWith(QLatin1String(":/")))
        return {};
    return QDir::cleanPath(base.absoluteFilePath(path));
}

QString localAsset(const QString& importedPath, const QDir& base)
{
    const QString path = localPath(importedPath, base);
    const QFileInfo info(path);
    return Artwork::isRasterFile(info) ? path : QString();
}

QJsonObject localAssets(QJsonObject assets, const QDir& base)
{
    for (const QString& field : { QStringLiteral("boxFront"), QStringLiteral("autoCover"),
                                  QStringLiteral("boxArt"), QStringLiteral("logo") }) {
        assets.insert(field, localAsset(assets.value(field).toString(), base));
    }
    if (assets.value("boxFront").toString().isEmpty()) {
        const QString automatic = assets.value("autoCover").toString();
        assets.insert("boxFront", automatic.isEmpty() ? assets.value("boxArt").toString() : automatic);
    }
    QJsonArray screenshots;
    const QJsonArray importedScreenshots = assets.value("screenshots").toArray();
    for (const QJsonValue& screenshot : importedScreenshots) {
        const QString path = localAsset(screenshot.toString(), base);
        if (!path.isEmpty())
            screenshots.append(path);
    }
    assets.insert("screenshots", screenshots);
    return assets;
}

bool validateRecords(const QJsonArray& collections, const QJsonArray& games, QString& error)
{
    QSet<QString> consoles;
    for (const QJsonValue& value : collections) {
        const QString id = value.toObject().value("shortname").toString();
        if (id.trimmed().isEmpty() || id.contains(QChar::Null) || consoles.contains(id)) {
            error = QStringLiteral("Each collection needs a unique shortname.");
            return false;
        }
        consoles.insert(id);
    }

    QSet<QString> ids;
    for (const QJsonValue& value : games) {
        const QJsonObject object = value.toObject();
        const QString id = object.value("id").toString();
        if (id.trimmed().isEmpty() || id.contains(QChar::Null) || ids.contains(id)) {
            error = QStringLiteral("Each game needs a unique id.");
            return false;
        }
        ids.insert(id);
    }
    return true;
}

struct LoadResult {
    QJsonObject root;
    QString error;
};

LoadResult readLibrary(const QString& path, bool native)
{
    LoadResult result;
    const bool read = native ? scanLibrary(path, result.root, result.error)
                             : readExport(path, result.root, result.error);
    if (!read)
        return result;

    const QJsonArray consoles = result.root.value("collections").toArray();
    const QJsonArray records = result.root.value("games").toArray();
    if (!validateRecords(consoles, records, result.error) || native)
        return result;

    const QDir base = QFileInfo(path).absoluteDir();
    const QString home = localPath(result.root.value("home").toString(), base);
    result.root.insert("home", home.isEmpty() ? QDir::homePath() : home);

    QJsonArray normalizedCollections;
    for (const QJsonValue& value : consoles) {
        QJsonObject collection = value.toObject();
        const QString icon = localAsset(collection.value("icon").toString(), base);
        collection.insert("icon", icon.isEmpty() ? QString()
            : QUrl::fromLocalFile(icon).toString(QUrl::FullyEncoded));
        normalizedCollections.append(collection);
    }
    result.root.insert("collections", normalizedCollections);

    QJsonArray normalizedGames;
    for (const QJsonValue& value : records) {
        QJsonObject game = value.toObject();
        game.insert("file", localPath(game.value("file").toString(), base));
        const QJsonObject rawAssets = game.value("assets").toObject();
        const QJsonObject assets = localAssets(rawAssets, base);
        game.insert("assets", assets);
        // Some legacy scrapers stored JPEG scans under the fixed name
        // boxFront.png. Never expose these mismatched files as image URLs.
        game.remove("legacyScan");
        if (assets.value("boxArt").toString().isEmpty()) {
            const QString scan = localPath(rawAssets.value("boxArt").toString(), base);
            if (scan.endsWith(QLatin1String(".png"), Qt::CaseInsensitive))
                game.insert("legacyScan", scan);
        }
        normalizedGames.append(game);
    }
    result.root.insert("games", normalizedGames);
    return result;
}

QStringList launchCommand(QJsonObject& game, bool native, bool allowLegacyLaunch)
{
    if (!game.value("blocked").toString().isEmpty())
        return {};
    if (game.value("file").toString().isEmpty()) {
        game.insert("blocked", QStringLiteral("No local ROM file configured for this game."));
        return {};
    }

    if (native) {
        const QString program = game.value("launchProgram").toString();
        if (program.isEmpty()) {
            game.insert("blocked", QStringLiteral("Add an emulator for this system in the library configuration."));
            return {};
        }
        QStringList command{program};
        const QJsonArray arguments = game.value("launchArguments").toArray();
        for (const QJsonValue& arg : arguments)
            command.append(arg.toString());
        return command;
    }

    const QString raw = game.value("launch").toString();
    if (raw.trimmed().isEmpty()) {
        game.insert("blocked", QStringLiteral("No launch command in the imported library."));
        return {};
    }
    if (!allowLegacyLaunch) {
        game.insert("blocked", QStringLiteral("Launch commands are disabled for imported libraries. Open a trusted export with --trust-legacy-launch."));
        return {};
    }

    const QStringList command = tokenizeCommand(raw);
    if (command.isEmpty() || command.first().isEmpty()) {
        game.insert("blocked", QStringLiteral("The imported launch command is invalid."));
        return {};
    }
    return command;
}

} // namespace

// ── GameListModel ────────────────────────────────────────────────────

GameListModel::GameListModel(QObject* parent) : QAbstractListModel(parent) {}

int GameListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_games.size();
}

QVariant GameListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_games.size())
        return {};
    if (role == ModelDataRole)
        return QVariant::fromValue(m_games.at(index.row()));
    return {};
}

QHash<int, QByteArray> GameListModel::roleNames() const
{
    return { { ModelDataRole, QByteArrayLiteral("modelData") } };
}

void GameListModel::setGames(const QList<Game*>& games)
{
    beginResetModel();
    for (Game* game : m_games)
        disconnect(game, nullptr, this, nullptr);
    m_games = games;
    for (int row = 0; row < m_games.size(); ++row) {
        Game* game = m_games.at(row);
        const auto notify = [this, row]() {
            const QModelIndex item = index(row, 0);
            emit dataChanged(item, item);
        };
        connect(game, &Game::favoriteChanged, this, notify);
        connect(game, &Game::completedChanged, this, notify);
        connect(game, &Game::statsChanged, this, notify);
    }
    endResetModel();
    emit countChanged();
}

Game* GameListModel::get(int i) const
{
    return (i >= 0 && i < m_games.size()) ? m_games.at(i) : nullptr;
}

// ── CollectionListModel ──────────────────────────────────────────────

CollectionListModel::CollectionListModel(QObject* parent) : QAbstractListModel(parent) {}

int CollectionListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant CollectionListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size())
        return {};
    if (role == ModelDataRole)
        return QVariant::fromValue(m_items.at(index.row()));
    return {};
}

QHash<int, QByteArray> CollectionListModel::roleNames() const
{
    return { { ModelDataRole, QByteArrayLiteral("modelData") } };
}

void CollectionListModel::setItems(const QList<Collection*>& items)
{
    beginResetModel();
    m_items = items;
    endResetModel();
    emit countChanged();
}

Collection* CollectionListModel::get(int i) const
{
    return (i >= 0 && i < m_items.size()) ? m_items.at(i) : nullptr;
}

// ── Library ──────────────────────────────────────────────────────────

Library::Library(QObject* parent) : QObject(parent), m_home(QDir::homePath()) {}

bool Library::load(const QString& path, bool allowLegacyLaunch)
{
    if (m_loading)
        return false;
    m_path = QFileInfo(path).absoluteFilePath();
    m_native = false;
    m_allowLegacyLaunch = allowLegacyLaunch;
    return reload();
}

bool Library::loadConfig(const QString& path)
{
    if (m_loading)
        return false;
    m_path = QFileInfo(path).absoluteFilePath();
    m_native = true;
    m_allowLegacyLaunch = false;
    return reload();
}

bool Library::reload()
{
    if (m_loading)
        return false;
    m_loading = true;
    const LoadResult result = readLibrary(m_path, m_native);
    return apply(result.root, result.error);
}

bool Library::reloadAsync(std::function<bool()> canApply)
{
    if (m_loading)
        return false;
    m_loading = true;
    auto* watcher = new QFutureWatcher<LoadResult>(this);
    connect(watcher, &QFutureWatcher<LoadResult>::finished, this,
            [this, watcher, canApply = std::move(canApply)]() {
        const LoadResult result = watcher->result();
        watcher->deleteLater();
        if (result.error.isEmpty() && canApply && !canApply()) {
            apply({}, QStringLiteral("Refresh paused because game progress or preferences could not be saved."));
            return;
        }
        apply(result.root, result.error);
    });
    watcher->setFuture(QtConcurrent::run([path = m_path, native = m_native]() {
        return readLibrary(path, native);
    }));
    return true;
}

bool Library::apply(const QJsonObject& root, const QString& error)
{
    m_error = error;
    if (!m_error.isEmpty()) {
        m_loading = false;
        emit statusChanged();
        emit loadFailed();
        return false;
    }

    const QJsonArray consoles = root.value("collections").toArray();
    const QJsonArray records = root.value("games").toArray();
    m_generated = root.value("generated").toString();
    m_home = root.value("home").toString();

    QHash<QString, Collection*> byShort;
    QList<Collection*> collections;
    collections.reserve(consoles.size());
    for (const QJsonValue& v : consoles) {
        auto* c = new Collection(v.toObject(), this);
        byShort.insert(c->shortName(), c);
        collections << c;
    }

    m_byId.clear();
    m_byId.reserve(records.size());
    QList<Game*> games;
    games.reserve(records.size());
    for (const QJsonValue& v : records) {
        QJsonObject o = v.toObject();
        const QStringList command = launchCommand(o, m_native, m_allowLegacyLaunch);
        Collection* c = byShort.value(o.value("collection").toString(), nullptr);
        auto* g = new Game(o, c, this);
        g->setLaunchCommand(command);
        games << g;
        m_byId.insert(g->id(), g);
    }

    // Two releases of one game on one console need their versions on
    // show, or the shelf offers two identical tiles.
    QHash<QString, QList<Game*>> sameTitle;
    for (Game* g : games)
        sameTitle[(g->collection() ? g->collection()->shortName() : QString())
                  + QChar::Null + g->title().toCaseFolded()].append(g);
    for (const QList<Game*>& group : std::as_const(sameTitle))
        if (group.size() > 1)
            for (Game* g : group)
                g->setAmbiguous(true);

    // Collections with no games are kept: the rail offers to show them,
    // and a console you have not filled yet is still part of the shelf.
    const QList<Game*> previousGames = m_games.games();
    const QList<Collection*> previousCollections = m_collections.items();
    m_collections.setItems(collections);
    m_games.setGames(games);
    for (Game* game : previousGames)
        game->deleteLater();
    for (Collection* collection : previousCollections)
        collection->deleteLater();

    m_loaded = true;
    m_loading = false;
    emit statusChanged();
    emit reloaded();
    return true;
}

QList<Game*> Library::gamesOf(const QString& shortName) const
{
    QList<Game*> out;
    for (Game* g : m_games.games())
        if (g->collection() && g->collection()->shortName() == shortName)
            out << g;
    return out;
}

Game* Library::byId(const QString& id) const
{
    return m_byId.value(id, nullptr);
}

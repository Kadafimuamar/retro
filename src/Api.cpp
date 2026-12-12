#include "Api.h"
#include "Library.h"
#include "Launcher.h"
#include "Memory.h"
#include "Keys.h"
#include "Covers.h"
#include "IiDB.h"
#include "Gamepad.h"
#include "Catalogue.h"
#include "Game.h"
#include "StateFile.h"

#include <QFileInfo>
#include <QQuickWindow>
#include <limits>

Api::Api(const QString& libraryPath, const QString& configDir,
         const QString& nativeConfigPath, bool allowLegacyLaunch, QObject* parent)
    : QObject(parent)
    , m_library(new Library(this))
    , m_launcher(new Launcher(this))
    , m_memory(new Memory(configDir + QStringLiteral("/memory.json"), this))
    , m_keys(new Keys(configDir + QStringLiteral("/keys.json"), this))
    , m_covers(new Covers(configDir + QStringLiteral("/covers"), this))
    , m_iidb(new IiDB(m_covers, this))
    , m_gamepad(new Gamepad(configDir + QStringLiteral("/pad.json"), this))
    , m_catalogue(new Catalogue(configDir + QStringLiteral("/collections.json"), m_covers, this))
    , m_statePath(configDir + QStringLiteral("/state.json"))
    , m_cataloguePath(QFileInfo(nativeConfigPath.isEmpty() ? libraryPath
                                                          : nativeConfigPath).absolutePath()
                      + QStringLiteral("/catalogue.json"))
{
    connect(m_launcher, &Launcher::errorOccurred, this, [this](const QString& msg, Game* g) {
        emit launchFailed(msg, g);
    });
    connect(m_launcher, &Launcher::finished, this, [this](Game* g, int seconds) {
        // The emulator had the pad; take it back.
        m_gamepad->setActive(true);
        if (g && seconds >= 5) {
            auto& activity = m_pendingSessions[g->id()];
            ++activity.count;
            activity.seconds += seconds;
            activity.latest = g->lastPlayed();
            saveState();
        }
        emit gameFinished(g, seconds);
    });
    connect(m_launcher, &Launcher::errorOccurred, this, [this](const QString&, Game*) {
        m_gamepad->setActive(true);
    });
    // While a game is up the pad is the emulator's, and our window is
    // hidden anyway — arrows landing here would move a selection
    // nobody can see, and B would back out of a page nobody is on.
    connect(m_launcher, &Launcher::runningChanged, this, [this]() {
        m_gamepad->setActive(!m_launcher->running());
    });

    connect(m_covers, &Covers::failed, this, [this](Game*, const QString& why) {
        emit notice(why);
    });
    connect(m_iidb, &IiDB::failed, this, [this](const QString& why) {
        emit notice(why);
    });
    connect(m_memory, &Memory::saveFailed, this, [this]() {
        emit notice(QStringLiteral("Could not save interface preferences (memory.json)"));
    });
    connect(m_catalogue, &Catalogue::saveFailed, this, [this]() {
        emit notice(QStringLiteral("Could not save collection preferences (collections.json)"));
    });

    if (nativeConfigPath.isEmpty())
        m_library->load(libraryPath, allowLegacyLaunch);
    else
        m_library->loadConfig(nativeConfigPath);
    loadState();
    wireGames();
    emit statsChanged();

    m_catalogue->load(m_cataloguePath);
    m_catalogue->matchAgainst(m_library);
    connect(m_library, &Library::reloaded, this, [this]() {
        loadState();
        wireGames();
        m_catalogue->load(m_cataloguePath);
        m_catalogue->matchAgainst(m_library);
        emit libraryChanged();
        emit statsChanged();
        finishRefresh(true);
    });
    connect(m_library, &Library::loadFailed, this, [this]() {
        emit libraryChanged();
        finishRefresh(false);
    });
}

QObject* Api::allGamesObject() const { return m_library->games(); }
QObject* Api::collectionsObject() const { return m_library->collections(); }
QObject* Api::keysObject() const { return m_keys; }
QObject* Api::memoryObject() const { return m_memory; }
QObject* Api::coversObject() const { return m_covers; }

int Api::completedCount() const
{
    int n = 0;
    for (Game* g : m_library->games()->games())
        if (g->completed())
            n++;
    return n;
}

qint64 Api::playTimeTotal() const
{
    qint64 secs = 0;
    for (Game* g : m_library->games()->games())
        secs += g->playTime();
    return secs;
}
QObject* Api::iidbObject() const { return m_iidb; }
QObject* Api::padObject() const { return m_gamepad; }
QObject* Api::catalogueObject() const { return m_catalogue; }
QString Api::home() const { return m_library->homePath(); }
QString Api::error() const { return m_library->error(); }

void Api::setWindow(QQuickWindow* window)
{
    m_launcher->setWindow(window);
    m_gamepad->setWindow(window);
}

void Api::wireGames()
{
    for (Game* g : m_library->games()->games()) {
        connect(g, &Game::launchRequested, this, &Api::launchGame, Qt::UniqueConnection);
        connect(g, &Game::favoriteChanged, this, [this, g]() {
            updateGameState(g, {{QStringLiteral("favorite"), g->favorite()}});
        });
        connect(g, &Game::completedChanged, this, [this, g]() {
            updateGameState(g, {{QStringLiteral("completed"), g->completed()}});
        });
        connect(g, &Game::completedChanged, this, &Api::statsChanged, Qt::UniqueConnection);
        connect(g, &Game::timeToBeatChanged, this, [this, g]() {
            const int seconds = g->ownTimeToBeat();
            updateGameState(g, {{QStringLiteral("timeToBeat"), seconds > 0
                ? QJsonValue(seconds) : QJsonValue(QJsonValue::Null)}});
        });
        connect(g, &Game::statsChanged, this, &Api::statsChanged, Qt::UniqueConnection);
    }
}

void Api::launchGame(Game* game)
{
    if (m_refreshing) {
        emit launchFailed(QStringLiteral("Wait for the library refresh before launching a game"), game);
        return;
    }
    m_launcher->launch(game);
}

// ── favourites, completion and play time ─────────────────────────────
// Kept beside the library rather than inside it: library.json is
// generated and replaced wholesale, and none of this should be lost
// when it is.

void Api::loadState()
{
    QJsonObject root;
    if (!StateFile::read(m_statePath, root))
        return;
    for (Game* g : m_library->games()->games()) {
        const QJsonObject o = root.value(g->id()).toObject();
        if (o.isEmpty())
            continue;
        g->setFavorite(o.value("favorite").toBool());
        g->setCompleted(o.value("completed").toBool());
        g->restoreTimeToBeat(o.value("timeToBeat").toInt());
        const QString last = o.value("lastPlayed").toString();
        g->restoreStats(qMax(0, o.value("playCount").toInt()),
                        qMax(0, o.value("playTime").toInt()),
                        last.isEmpty() ? QDateTime()
                                       : QDateTime::fromString(last, Qt::ISODate));
    }
}

void Api::updateGameState(Game* game, const QJsonObject& fields)
{
    QJsonObject pending = m_pendingState.value(game->id()).toObject();
    for (auto it = fields.constBegin(); it != fields.constEnd(); ++it)
        pending.insert(it.key(), it.value());
    m_pendingState.insert(game->id(), pending);
    saveState();
}

void Api::saveState()
{
    if (m_pendingState.isEmpty() && m_pendingSessions.isEmpty())
        return;

    QHash<QString, QJsonObject> mergedSessions;
    const bool saved = StateFile::update(m_statePath, [this, &mergedSessions](QJsonObject& root) {
        for (auto it = m_pendingState.constBegin(); it != m_pendingState.constEnd(); ++it) {
            QJsonObject state = root.value(it.key()).toObject();
            const QJsonObject fields = it.value().toObject();
            for (auto field = fields.constBegin(); field != fields.constEnd(); ++field) {
                if (field.value().isNull())
                    state.remove(field.key());
                else
                    state.insert(field.key(), field.value());
            }
            root.insert(it.key(), state);
        }
        for (auto it = m_pendingSessions.constBegin(); it != m_pendingSessions.constEnd(); ++it) {
            QJsonObject state = root.value(it.key()).toObject();
            constexpr qint64 max = std::numeric_limits<int>::max();
            const qint64 count = qMax(0, state.value("playCount").toInt()) + it->count;
            const qint64 seconds = qMax(0, state.value("playTime").toInt()) + it->seconds;
            state.insert("playCount", qMin(count, max));
            state.insert("playTime", qMin(seconds, max));
            const auto last = QDateTime::fromString(state.value("lastPlayed").toString(), Qt::ISODate);
            if (!last.isValid() || it->latest > last)
                state.insert("lastPlayed", it->latest.toString(Qt::ISODate));
            root.insert(it.key(), state);
            mergedSessions.insert(it.key(), state);
        }
    });
    if (!saved) {
        emit notice(QStringLiteral("Could not save game progress or preferences (state.json)"));
        return;
    }
    m_pendingState = {};
    m_pendingSessions.clear();
    for (auto it = mergedSessions.constBegin(); it != mergedSessions.constEnd(); ++it) {
        if (auto* game = m_library->byId(it.key())) {
            game->restoreStats(it->value("playCount").toInt(), it->value("playTime").toInt(),
                               QDateTime::fromString(it->value("lastPlayed").toString(), Qt::ISODate));
        }
    }
}

bool Api::canReload()
{
    if (m_launcher->running()) {
        emit notice(QStringLiteral("Close the emulator before refreshing your library"));
        return false;
    }
    saveState();
    return m_pendingState.isEmpty() && m_pendingSessions.isEmpty();
}

bool Api::reload()
{
    return !m_refreshing && canReload() && m_library->reload();
}

void Api::refreshLibrary()
{
    if (m_refreshing || !canReload())
        return;

    m_countBeforeRefresh = m_library->games()->rowCount();
    m_refreshing = true;
    if (!m_library->reloadAsync([this]() { return canReload(); })) {
        m_refreshing = false;
        return;
    }
    emit refreshingChanged();
    emit notice(QStringLiteral("Refreshing library…"));
}

void Api::finishRefresh(bool ok)
{
    if (!m_refreshing)
        return;
    const int added = m_library->games()->rowCount() - m_countBeforeRefresh;
    m_refreshing = false;
    emit refreshingChanged();

    if (!ok) {
        emit notice(m_library->error());
        return;
    }
    if (!m_catalogue->error().isEmpty()) {
        emit notice(m_catalogue->error());
        return;
    }
    emit notice(added > 0 ? tr("%n new game(s)", nullptr, added)
                          : QStringLiteral("Library refreshed"));
}

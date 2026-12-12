#include "Catalogue.h"
#include "Artwork.h"
#include "Library.h"
#include "Game.h"
#include "Collection.h"
#include "Covers.h"
#include "StateFile.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QSignalBlocker>
#include <QUrl>
#include <algorithm>
#include <utility>

namespace {

QString localCover(const QString& directory, const QString& name)
{
    if (name.isEmpty() || QDir::isAbsolutePath(name) || !QUrl(name).isRelative())
        return {};
    const QString base = QDir(directory).canonicalPath();
    const QFileInfo info(QDir(directory).filePath(name));
    if (base.isEmpty() || !info.isFile())
        return {};
    const QString path = info.canonicalFilePath();
    const QString relative = QDir(base).relativeFilePath(path);
    if (path.isEmpty() || relative == QLatin1String("..")
        || relative.startsWith(QLatin1String("../")) || QDir::isAbsolutePath(relative)
        || !Artwork::isRasterFile(QFileInfo(path)))
        return {};
    return QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded);
}

// The same reduction pegasus-library's base_key performs, so a ROM and
// a catalogue entry meet in the middle rather than one guessing at the
// other: everything after an opening bracket dropped, accents folded,
// punctuation gone, case flattened.
QString comparable(const QString& title)
{
    QString s = title;
    const int cut = s.indexOf(QLatin1Char('('));
    const int sq = s.indexOf(QLatin1Char('['));
    const int first = (cut >= 0 && sq >= 0) ? qMin(cut, sq) : qMax(cut, sq);
    if (first > 0)
        s = s.left(first);
    s = s.normalized(QString::NormalizationForm_KD).toLower();

    QString out;
    out.reserve(s.size());
    for (const QChar c : s) {
        if (c.category() == QChar::Mark_NonSpacing)
            continue;                       // the accent itself
        if (c == QLatin1Char('\'') || c == QChar(0x2019))
            continue;                       // see fold() in pegasus-library
        if (c.isLetterOrNumber())
            out.append(c);
        else if (!out.isEmpty() && !out.endsWith(QLatin1Char(' ')))
            out.append(QLatin1Char(' '));
    }
    return out.trimmed();
}

void setMembership(QJsonObject& root, const QString& field, const QString& id, bool contains)
{
    QJsonArray values;
    for (const QJsonValue& value : root.value(field).toArray())
        if (value.toString() != id)
            values.append(value);
    if (contains)
        values.append(id);
    root.insert(field, values);
}

} // namespace


// ── one release ──────────────────────────────────────────────────────

CatalogueEntry::CatalogueEntry(const QJsonObject& j, const QString& franchise,
                               const QString& directory, Covers* covers, QObject* parent)
    : QObject(parent)
    , m_id(j.value("id").toString())
    , m_name(j.value("name").toString())
    , m_franchise(franchise)
    , m_console(j.value("console").toString())
    , m_platform(j.value("platform").toString())
    , m_localCover(localCover(directory, j.value("cover").toString()))
    , m_developer(j.value("developer").toString())
    , m_publisher(j.value("publisher").toString())
    , m_key(j.value("key").toString())
    , m_year(qBound(0, j.value("year").toInt(), 9999))
    , m_covers(covers)
{
    const QString k = j.value("kind").toString();
    if (!k.isEmpty())
        m_kind = k;
    // Only a real release counts toward a collection by default. The
    // rest stay in the catalogue, visible and switchable, but a
    // percentage built on demo discs is not a percentage.
    m_counts = isGame();
    if (m_key.isEmpty())
        m_key = comparable(m_name);
}

QString CatalogueEntry::cover() const
{
    if (m_match && owned()) {
        const QString custom = m_covers ? m_covers->urlFor(m_match) : QString();
        if (!custom.isEmpty())
            return custom;
        const QVariantMap a = m_match->assets();
        const QString local = a.value(QStringLiteral("boxFront")).toString();
        if (!local.isEmpty())
            return local;
    }
    return m_localCover;
}

bool CatalogueEntry::owned() const
{
    if (m_override >= 0)
        return m_override == 1;
    return m_match != nullptr;
}

QString CatalogueEntry::matchedGameId() const
{
    return m_match && owned() ? m_match->id() : QString();
}

void CatalogueEntry::refreshCover(Game* game)
{
    if (m_match == game)
        emit stateChanged();
}

void CatalogueEntry::setOverride(int tri)
{
    if (m_override == tri)
        return;
    m_override = tri;
    emit stateChanged();
}

void CatalogueEntry::setWishlisted(bool v)
{
    if (m_wishlisted == v)
        return;
    m_wishlisted = v;
    emit stateChanged();
}

void CatalogueEntry::setCounts(bool v)
{
    if (m_counts == v)
        return;
    m_counts = v;
    emit stateChanged();
}

void CatalogueEntry::setMatched(Game* g)
{
    if (m_match == g)
        return;
    m_match = g;
    emit stateChanged();        // the cover changes with the match
}


// ── models ───────────────────────────────────────────────────────────

EntryListModel::EntryListModel(QObject* parent) : QAbstractListModel(parent) {}

int EntryListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

QVariant EntryListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= m_entries.size() || role != ModelDataRole)
        return {};
    return QVariant::fromValue(m_entries.at(index.row()));
}

QHash<int, QByteArray> EntryListModel::roleNames() const
{
    return { { ModelDataRole, "modelData" } };
}

void EntryListModel::setEntries(const QList<CatalogueEntry*>& e)
{
    beginResetModel();
    for (const auto& connection : m_entryConnections)
        disconnect(connection);
    m_entryConnections.clear();
    m_entries = e;
    for (int row = 0; row < m_entries.size(); ++row) {
        m_entryConnections.append(connect(m_entries.at(row), &CatalogueEntry::stateChanged,
                                         this, [this, row]() {
            const QModelIndex item = index(row, 0);
            emit dataChanged(item, item, {ModelDataRole});
        }));
    }
    endResetModel();
    emit countChanged();
}

CatalogueEntry* EntryListModel::get(int i) const
{
    return (i >= 0 && i < m_entries.size()) ? m_entries.at(i) : nullptr;
}


Franchise::Franchise(const QString& name, const QList<CatalogueEntry*>& games,
                     QObject* parent)
    : QObject(parent), m_name(name), m_games(games)
{
    m_model.setEntries(games);
    for (CatalogueEntry* e : games)
        connect(e, &CatalogueEntry::stateChanged, this, &Franchise::tallyChanged);
}

int Franchise::total() const
{
    int n = 0;
    for (CatalogueEntry* e : m_games)
        if (e->counts())
            n++;
    return n;
}

int Franchise::owned() const
{
    int n = 0;
    for (CatalogueEntry* e : m_games)
        if (e->counts() && e->owned())
            n++;
    return n;
}

int Franchise::percent() const
{
    const int t = total();
    return t > 0 ? qRound(100.0 * owned() / t) : 0;
}

QString Franchise::console() const
{
    // Whichever console the earliest game in the run came out on, so
    // the badge says where the series started.
    const CatalogueEntry* first = nullptr;
    for (CatalogueEntry* e : m_games)
        if (e->year() > 0 && (!first || e->year() < first->year()))
            first = e;
    if (first)
        return first->console();
    return m_games.isEmpty() ? QString() : m_games.first()->console();
}

int Franchise::firstYear() const
{
    int y = 0;
    for (CatalogueEntry* e : m_games)
        if (e->year() > 0 && (y == 0 || e->year() < y))
            y = e->year();
    return y;
}

QString Franchise::cover() const
{
    // Something you own, if there is one — a shelf of series should
    // look like your shelf, not a shop window.
    for (CatalogueEntry* e : m_games)
        if (e->owned() && !e->cover().isEmpty())
            return e->cover();
    for (CatalogueEntry* e : m_games)
        if (!e->cover().isEmpty())
            return e->cover();
    return {};
}


FranchiseListModel::FranchiseListModel(QObject* parent) : QAbstractListModel(parent) {}

int FranchiseListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant FranchiseListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= m_items.size() || role != ModelDataRole)
        return {};
    return QVariant::fromValue(m_items.at(index.row()));
}

QHash<int, QByteArray> FranchiseListModel::roleNames() const
{
    return { { ModelDataRole, "modelData" } };
}

void FranchiseListModel::setItems(const QList<Franchise*>& items)
{
    beginResetModel();
    m_items = items;
    endResetModel();
    emit countChanged();
}

Franchise* FranchiseListModel::get(int i) const
{
    return (i >= 0 && i < m_items.size()) ? m_items.at(i) : nullptr;
}


// ── the catalogue ────────────────────────────────────────────────────

Catalogue::Catalogue(const QString& statePath, Covers* covers, QObject* parent)
    : QObject(parent), m_statePath(statePath), m_covers(covers)
{
    if (covers) {
        connect(covers, &Covers::changed, this, [this](Game* game) {
            for (CatalogueEntry* entry : m_entries)
                entry->refreshCover(game);
        });
    }
}

bool Catalogue::load(const QString& path)
{
    QJsonObject root;
    const QFileInfo info(path);
    const bool missing = !info.exists() && !info.isSymLink();
    if (!missing && (!StateFile::read(path, root) || !root.value("franchises").isObject())) {
        m_error = QStringLiteral("Could not read catalogue.json. It must contain a franchises object.");
        emit reloaded();
        return false;
    }

    m_error.clear();
    if (!missing || m_loaded)
        replaceEntries(root, info.absolutePath(), !missing);
    else
        emit reloaded();
    return !missing;
}

void Catalogue::replaceEntries(const QJsonObject& root, const QString& directory, bool loaded)
{
    const QList<Franchise*> oldList = std::exchange(m_list, {});
    const QList<CatalogueEntry*> oldEntries = std::exchange(m_entries, {});
    m_byId.clear();
    m_built = root.value("built").toString();

    const QJsonObject fams = root.value("franchises").toObject();
    QStringList names = fams.keys();
    std::sort(names.begin(), names.end(), [](const QString& a, const QString& b) {
        return QString::compare(a, b, Qt::CaseInsensitive) < 0;
    });

    for (const QString& fam : names) {
        QList<CatalogueEntry*> games;
        const QJsonArray arr = fams.value(fam).toArray();
        for (const QJsonValue& v : arr) {
            auto* e = new CatalogueEntry(v.toObject(), fam, directory, m_covers, this);
            if (e->id().trimmed().isEmpty() || e->name().trimmed().isEmpty()
                || m_byId.contains(e->id())) {
                delete e;
                continue;
            }
            games.append(e);
            m_entries.append(e);
            m_byId.insert(e->id(), e);
            connect(e, &CatalogueEntry::stateChanged, this, &Catalogue::tallyChanged);
        }
        if (games.isEmpty())
            continue;
        m_list.append(new Franchise(fam, games, this));
    }

    {
        const QSignalBlocker batch(this);
        loadState();
    }

    m_loaded = loaded;
    m_franchises.setItems(m_list);
    m_all.setEntries(m_entries);
    for (Franchise* franchise : oldList)
        franchise->deleteLater();
    for (CatalogueEntry* item : oldEntries)
        item->deleteLater();
    emit reloaded();
    emit tallyChanged();
}

int Catalogue::totalGames() const
{
    int n = 0;
    for (Franchise* f : m_list)
        n += f->total();
    return n;
}

int Catalogue::totalOwned() const
{
    int n = 0;
    for (Franchise* f : m_list)
        n += f->owned();
    return n;
}

int Catalogue::totalWishlisted() const
{
    int n = 0;
    for (CatalogueEntry* e : m_entries)
        if (e->wishlisted() && !e->owned())
            n++;
    return n;
}

// Match every catalogue entry against the games on disk.
//
// Keyed on console AND title: the same name on two consoles is two
// different releases, and matching on title alone would call the
// GameCube Twilight Princess owned because you have the Wii one.
void Catalogue::matchAgainst(Library* library)
{
    if (!library || m_entries.isEmpty())
        return;

    QHash<QPair<QString, QString>, Game*> byKey;
    for (Game* g : library->games()->games()) {
        if (!g->collection())
            continue;
        // The shown title, and the file name it may have been tidied
        // from: "Legend of Zelda, The (USA)" and "The Legend of Zelda"
        // both reach an entry written either way.
        const QString keys[] = { comparable(g->title()),
                                 comparable(QFileInfo(g->file()).completeBaseName()) };
        for (const QString& key : keys) {
            const QPair<QString, QString> identity{g->collection()->shortName(), key};
            if (!key.isEmpty() && !byKey.contains(identity))
                byKey.insert(identity, g);
        }
    }

    {
        const QSignalBlocker batch(this);
        for (CatalogueEntry* e : m_entries)
            e->setMatched(byKey.value({e->console(), e->key()}));
    }

    emit tallyChanged();
}

CatalogueEntry* Catalogue::entry(const QString& id) const
{
    return m_byId.value(id);
}

void Catalogue::setWishlisted(const QString& id, bool on)
{
    if (CatalogueEntry* e = m_byId.value(id);
        e && updateState(id, {{QStringLiteral("wishlist"), on}}))
        e->setWishlisted(on);
}

void Catalogue::setOwnedByHand(const QString& id, bool on)
{
    if (CatalogueEntry* e = m_byId.value(id);
        e && updateState(id, {{QStringLiteral("owned"), on},
                              {QStringLiteral("notOwned"), !on}}))
        e->setOverride(on ? 1 : 0);
}

void Catalogue::clearOverride(const QString& id)
{
    if (CatalogueEntry* e = m_byId.value(id);
        e && updateState(id, {{QStringLiteral("owned"), false},
                              {QStringLiteral("notOwned"), false}}))
        e->setOverride(-1);
}

void Catalogue::setCounts(const QString& id, bool on)
{
    if (CatalogueEntry* e = m_byId.value(id);
        e && updateState(id, {{QStringLiteral("included"), on && !e->isGame()},
                              {QStringLiteral("excluded"), !on}}))
        e->setCounts(on);
}

// ── the decisions only you can make ──────────────────────────────────
// Ownership is recomputed from disk every time, so none of it is
// written down. What is written down is where you disagreed with the
// matcher, what you want, and what you have decided does not count.

void Catalogue::loadState()
{
    QJsonObject root;
    if (!StateFile::read(m_statePath, root))
        return;
    const QJsonArray wish = root.value("wishlist").toArray();
    for (const QJsonValue& v : wish)
        if (CatalogueEntry* e = m_byId.value(v.toString()))
            e->setWishlisted(true);
    const QJsonArray owned = root.value("owned").toArray();
    for (const QJsonValue& v : owned)
        if (CatalogueEntry* e = m_byId.value(v.toString()))
            e->setOverride(1);
    const QJsonArray notOwned = root.value("notOwned").toArray();
    for (const QJsonValue& v : notOwned)
        if (CatalogueEntry* e = m_byId.value(v.toString()))
            e->setOverride(0);
    const QJsonArray excluded = root.value("excluded").toArray();
    for (const QJsonValue& v : excluded)
        if (CatalogueEntry* e = m_byId.value(v.toString()))
            e->setCounts(false);
    for (const QJsonValue& v : root.value("included").toArray())
        if (CatalogueEntry* e = m_byId.value(v.toString()))
            e->setCounts(true);
}

bool Catalogue::updateState(const QString& id, const QHash<QString, bool>& changes)
{
    const bool saved = StateFile::update(m_statePath, [&](QJsonObject& root) {
        for (auto change = changes.constBegin(); change != changes.constEnd(); ++change)
            setMembership(root, change.key(), id, change.value());
    });
    if (!saved)
        emit saveFailed();
    return saved;
}


// ── filtering the catalogue ──────────────────────────────────────────

CatalogueFilterModel::CatalogueFilterModel(QObject* parent)
    : QSortFilterProxyModel(parent)
{
    setDynamicSortFilter(true);
    sort(0);
    connect(this, &QAbstractItemModel::rowsInserted,
            this, &CatalogueFilterModel::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved,
            this, &CatalogueFilterModel::countChanged);
    connect(this, &QAbstractItemModel::modelReset,
            this, &CatalogueFilterModel::countChanged);
}

void CatalogueFilterModel::bump()
{
    invalidate();
    emit criteriaChanged();
    emit countChanged();
}

void CatalogueFilterModel::setSearch(const QString& v)
{ if (m_search != v) { m_search = v; bump(); } }
void CatalogueFilterModel::setConsole(const QString& v)
{ if (m_console != v) { m_console = v; bump(); } }
void CatalogueFilterModel::setFranchise(const QString& v)
{ if (m_franchise != v) { m_franchise = v; bump(); } }
void CatalogueFilterModel::setDecade(const QString& v)
{ if (m_decade != v) { m_decade = v; bump(); } }
void CatalogueFilterModel::setHave(const QString& v)
{ if (m_have != v) { m_have = v; bump(); } }
void CatalogueFilterModel::setSortMode(const QString& v)
{ if (m_sortMode != v) { m_sortMode = v; invalidate(); sort(0); emit criteriaChanged(); } }
void CatalogueFilterModel::setShowExtras(bool v)
{ if (m_showExtras != v) { m_showExtras = v; bump(); } }
void CatalogueFilterModel::setSortAscending(bool v)
{ if (m_ascending != v) { m_ascending = v; invalidate(); sort(0); emit criteriaChanged(); } }

CatalogueEntry* CatalogueFilterModel::at(int sourceRow) const
{
    if (!sourceModel())
        return nullptr;
    const QModelIndex i = sourceModel()->index(sourceRow, 0);
    return i.data(EntryListModel::ModelDataRole).value<CatalogueEntry*>();
}

CatalogueEntry* CatalogueFilterModel::get(int row) const
{
    const QModelIndex i = index(row, 0);
    return i.isValid() ? i.data(EntryListModel::ModelDataRole).value<CatalogueEntry*>()
                       : nullptr;
}

// `ignoring` lets the option lists count what WOULD be available if
// that one facet were cleared, which is what stops the console list
// from offering a console with nothing behind it.
bool CatalogueFilterModel::passes(const CatalogueEntry* e, const QString& ignoring) const
{
    if (!e)
        return false;

    if (!m_showExtras && !e->isGame())
        return false;

    if (ignoring != QLatin1String("have")) {
        if (m_have == QLatin1String("missing") && e->owned())
            return false;
        if (m_have == QLatin1String("owned") && !e->owned())
            return false;
        if (m_have == QLatin1String("wishlist") && !e->wishlisted())
            return false;
    }
    if (ignoring != QLatin1String("console")
        && !m_console.isEmpty() && e->console() != m_console)
        return false;
    if (ignoring != QLatin1String("franchise")
        && !m_franchise.isEmpty() && e->franchise() != m_franchise)
        return false;
    if (ignoring != QLatin1String("decade") && !m_decade.isEmpty()) {
        const int y = e->year();
        if (y <= 0)
            return false;
        if (QString::number((y / 10) * 10) + QStringLiteral("s") != m_decade)
            return false;
    }
    if (!m_search.isEmpty()
        && !e->name().contains(m_search, Qt::CaseInsensitive)
        && !e->franchise().contains(m_search, Qt::CaseInsensitive))
        return false;
    return true;
}

bool CatalogueFilterModel::filterAcceptsRow(int row, const QModelIndex&) const
{
    return passes(at(row), QString());
}

bool CatalogueFilterModel::lessThan(const QModelIndex& ai, const QModelIndex& bi) const
{
    auto* a = ai.data(EntryListModel::ModelDataRole).value<CatalogueEntry*>();
    auto* b = bi.data(EntryListModel::ModelDataRole).value<CatalogueEntry*>();
    if (!a || !b)
        return false;

    int cmp = 0;
    if (m_sortMode == QLatin1String("title")) {
        cmp = QString::compare(a->name(), b->name(), Qt::CaseInsensitive);
    } else if (m_sortMode == QLatin1String("console")) {
        cmp = QString::compare(a->platform(), b->platform(), Qt::CaseInsensitive);
    } else {
        // Chronological. Undated last however the sort runs, rather
        // than heading the list with a row of blanks.
        const int ay = a->year() > 0 ? a->year() : 9999;
        const int by = b->year() > 0 ? b->year() : 9999;
        cmp = ay - by;
    }
    if (cmp == 0)
        cmp = QString::compare(a->name(), b->name(), Qt::CaseInsensitive);
    return m_ascending ? cmp < 0 : cmp > 0;
}

namespace {
QVariantList tallied(const QMap<QString, int>& counts,
                     const QMap<QString, QString>& labels)
{
    QVariantList out;
    for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
        QVariantMap m;
        m.insert(QStringLiteral("value"), it.key());
        m.insert(QStringLiteral("label"), labels.value(it.key(), it.key()));
        m.insert(QStringLiteral("count"), it.value());
        out.append(m);
    }
    return out;
}
} // namespace

QVariantList CatalogueFilterModel::consoleOptions() const
{
    QMap<QString, int> counts;
    QMap<QString, QString> labels;
    if (sourceModel())
        for (int r = 0; r < sourceModel()->rowCount(); ++r)
            if (CatalogueEntry* e = at(r))
                if (passes(e, QStringLiteral("console"))) {
                    counts[e->console()] += 1;
                    labels.insert(e->console(), e->platform());
                }
    return tallied(counts, labels);
}

QVariantList CatalogueFilterModel::franchiseOptions() const
{
    QMap<QString, int> counts;
    if (sourceModel())
        for (int r = 0; r < sourceModel()->rowCount(); ++r)
            if (CatalogueEntry* e = at(r))
                if (passes(e, QStringLiteral("franchise")))
                    counts[e->franchise()] += 1;
    return tallied(counts, {});
}

QVariantList CatalogueFilterModel::decadeOptions() const
{
    QMap<QString, int> counts;
    if (sourceModel())
        for (int r = 0; r < sourceModel()->rowCount(); ++r)
            if (CatalogueEntry* e = at(r))
                if (e->year() > 0 && passes(e, QStringLiteral("decade")))
                    counts[QString::number((e->year() / 10) * 10)
                           + QStringLiteral("s")] += 1;
    return tallied(counts, {});
}

#include "GameFilterModel.h"
#include "Game.h"
#include "Collection.h"
#include "Library.h"

#include <QRegularExpression>
#include <QMap>

namespace {

// Compare two sort titles field by field.
//
// The library writes "<series>|<line>|<year>|<title>", and comparing
// that flat was wrong in a way that only showed up for games in no
// known series — those sort under their own title, so one game's
// series field can be a prefix of another's. "castlevania" against
// "castlevania ii: simon's quest" then compares '|' (124) against ' '
// (32), the separator loses, and the first Castlevania sorts after the
// second and third. Splitting first removes the separator from the
// comparison entirely, so the fix holds whatever the fields contain.
//
// Rank and year are compared as numbers. They are zero-padded and
// would compare correctly as text, but only for as long as they stay
// padded, and nothing here would notice if they stopped.
int compareSortTitles(const QString& x, const QString& y)
{
    const QStringList a = x.split(QLatin1Char('|'));
    const QStringList b = y.split(QLatin1Char('|'));
    const int fields = qMax(a.size(), b.size());

    for (int i = 0; i < fields; ++i) {
        const QString fa = i < a.size() ? a.at(i) : QString();
        const QString fb = i < b.size() ? b.at(i) : QString();
        if (fa == fb)
            continue;

        if (i == 1 || i == 2) {             // line rank, then year
            bool oka = false, okb = false;
            const int na = fa.toInt(&oka);
            const int nb = fb.toInt(&okb);
            if (oka && okb)
                return na < nb ? -1 : (na > nb ? 1 : 0);
        }
        const int cmp = QString::compare(fa, fb, Qt::CaseInsensitive);
        if (cmp != 0)
            return cmp;
    }
    return 0;
}

} // namespace

GameFilterModel::GameFilterModel(QObject* parent)
    : QSortFilterProxyModel(parent)
{
    setDynamicSortFilter(true);
    sort(0);
    connect(this, &QAbstractItemModel::rowsInserted, this, &GameFilterModel::countChanged);
    connect(this, &QAbstractItemModel::rowsRemoved, this, &GameFilterModel::countChanged);
    connect(this, &QAbstractItemModel::modelReset, this, &GameFilterModel::countChanged);
}

Game* GameFilterModel::gameAt(int sourceRow) const
{
    if (!sourceModel())
        return nullptr;
    const QModelIndex idx = sourceModel()->index(sourceRow, 0);
    return idx.data(Qt::UserRole + 1).value<Game*>();
}

Game* GameFilterModel::get(int row) const
{
    if (row < 0 || row >= rowCount())
        return nullptr;
    return index(row, 0).data(Qt::UserRole + 1).value<Game*>();
}

void GameFilterModel::bump()
{
    invalidate();
    emit criteriaChanged();
    emit countChanged();
}

// ── normalisation, shared by the filter and the option lists ─────────

QStringList GameFilterModel::genresOf(const QString& field)
{
    QStringList out;
    static const QRegularExpression sep(QStringLiteral("[;,/]"));
    const QStringList parts = field.split(sep, Qt::SkipEmptyParts);
    for (const QString& raw : parts) {
        const QString g = raw.trimmed();
        if (!g.isEmpty() && !out.contains(g))
            out << g;
    }
    return out;
}

QString GameFilterModel::decadeOf(int year)
{
    if (year < 1970)
        return {};
    return QString::number((year / 10) * 10) + QStringLiteral("s");
}

QString GameFilterModel::completionOf(const Game* g)
{
    if (!g)
        return {};
    if (g->completed())
        return QStringLiteral("completed");
    return g->playCount() > 0 ? QStringLiteral("playing") : QStringLiteral("unplayed");
}

// ── criteria ─────────────────────────────────────────────────────────

void GameFilterModel::setCollection(const QString& v)
{ if (m_collection != v) { m_collection = v; bump(); } }
void GameFilterModel::setSearch(const QString& v)
{ if (m_search != v) { m_search = v; bump(); } }
void GameFilterModel::setFavouritesOnly(bool v)
{ if (m_favouritesOnly != v) { m_favouritesOnly = v; bump(); } }
void GameFilterModel::setGenres(const QStringList& v)
{ if (m_genres != v) { m_genres = v; bump(); } }
void GameFilterModel::setDecades(const QStringList& v)
{ if (m_decades != v) { m_decades = v; bump(); } }
void GameFilterModel::setFranchises(const QStringList& v)
{ if (m_franchises != v) { m_franchises = v; bump(); } }
void GameFilterModel::setCompletion(const QString& v)
{ if (m_completion != v) { m_completion = v; bump(); } }
void GameFilterModel::setPlayableOnly(bool v)
{ if (m_playableOnly != v) { m_playableOnly = v; bump(); } }
void GameFilterModel::setPlayedOnly(bool v)
{ if (m_playedOnly != v) { m_playedOnly = v; bump(); } }

void GameFilterModel::setSortMode(const QString& v)
{
    if (m_sortMode == v)
        return;
    m_sortMode = v;
    invalidate();
    emit criteriaChanged();
}

void GameFilterModel::setSortAscending(bool v)
{
    if (m_ascending == v)
        return;
    m_ascending = v;
    invalidate();
    emit criteriaChanged();
}

// ── the rules ────────────────────────────────────────────────────────

bool GameFilterModel::filterAcceptsRow(int row, const QModelIndex&) const
{
    Game* g = gameAt(row);
    if (!g)
        return false;

    if (!m_collection.isEmpty()) {
        if (!g->collection() || g->collection()->shortName() != m_collection)
            return false;
    }
    if (m_favouritesOnly && !g->favorite())
        return false;
    if (m_playedOnly && g->playCount() <= 0)
        return false;
    if (m_playableOnly && !g->playable())
        return false;
    if (!m_search.isEmpty() && !g->title().contains(m_search, Qt::CaseInsensitive)
        && !g->version().contains(m_search, Qt::CaseInsensitive))
        return false;

    // Facets AND together; each ORs within itself.
    if (!m_genres.isEmpty()) {
        bool hit = false;
        for (const QString& have : genresOf(g->genre()))
            if (m_genres.contains(have)) { hit = true; break; }
        if (!hit)
            return false;
    }
    if (!m_decades.isEmpty() && !m_decades.contains(decadeOf(g->releaseYear())))
        return false;
    if (!m_franchises.isEmpty() && !m_franchises.contains(g->franchise()))
        return false;
    if (!m_completion.isEmpty() && completionOf(g) != m_completion)
        return false;

    return true;
}

bool GameFilterModel::lessThan(const QModelIndex& ai, const QModelIndex& bi) const
{
    Game* a = ai.data(Qt::UserRole + 1).value<Game*>();
    Game* b = bi.data(Qt::UserRole + 1).value<Game*>();
    if (!a || !b)
        return false;

    int cmp = 0;
    if (m_sortMode == QLatin1String("title")) {
        cmp = QString::compare(a->title(), b->title(), Qt::CaseInsensitive);
    } else if (m_sortMode == QLatin1String("releaseYear")) {
        cmp = a->releaseYear() - b->releaseYear();
    } else if (m_sortMode == QLatin1String("added")) {
        if (a->added() != b->added())
            cmp = a->added() < b->added() ? -1 : 1;
    } else if (m_sortMode == QLatin1String("lastPlayed")) {
        if (a->lastPlayed() != b->lastPlayed())
            cmp = a->lastPlayed() < b->lastPlayed() ? -1 : 1;
    } else if (m_sortMode == QLatin1String("playTime")) {
        cmp = a->playTime() - b->playTime();
    } else {
        // Franchise: the sort title the library computed, which reads
        // "<series>|<line>|<year>|<title>" — one series is one run, in
        // release order, with its sub-series kept whole.
        cmp = compareSortTitles(a->sortBy(), b->sortBy());
    }

    if (cmp == 0)
        cmp = compareSortTitles(a->sortBy(), b->sortBy());
    return m_ascending ? cmp < 0 : cmp > 0;
}

// ── option lists for the filter panel ────────────────────────────────

static QVariantList tally(const QMap<QString, int>& counts, int minimum)
{
    QVariantList out;
    for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
        if (it.value() < minimum)
            continue;
        QVariantMap row;
        row.insert(QStringLiteral("name"), it.key());
        row.insert(QStringLiteral("count"), it.value());
        out << row;
    }
    return out;
}

QVariantList GameFilterModel::genreOptions() const
{
    QMap<QString, int> counts;
    if (auto* src = sourceModel())
        for (int i = 0; i < src->rowCount(); i++)
            if (Game* g = gameAt(i))
                for (const QString& s : genresOf(g->genre()))
                    counts[s] += 1;
    return tally(counts, 1);
}

QVariantList GameFilterModel::decadeOptions() const
{
    QMap<QString, int> counts;
    if (auto* src = sourceModel())
        for (int i = 0; i < src->rowCount(); i++)
            if (Game* g = gameAt(i)) {
                const QString d = decadeOf(g->releaseYear());
                if (!d.isEmpty())
                    counts[d] += 1;
            }
    return tally(counts, 1);
}

QVariantList GameFilterModel::franchiseOptions() const
{
    QMap<QString, int> counts;
    if (auto* src = sourceModel())
        for (int i = 0; i < src->rowCount(); i++)
            if (Game* g = gameAt(i))
                if (!g->franchise().isEmpty())
                    counts[g->franchise()] += 1;
    // A series of one game is just a game.
    return tally(counts, 2);
}

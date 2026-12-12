#pragma once
#include <QAbstractListModel>
#include <QSortFilterProxyModel>
#include <QHash>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>

class Library;
class Game;
class Covers;

// What exists, as opposed to what you own.
//
// The library is a list of ROMs on this disk. A collection needs the
// other list — every release in a series whether or not you have it —
// so that "14 of 48 Zelda games" means something. The two are kept
// apart on purpose: catalogue.json is built by
// `pegasus-launchbox catalogue` from the LaunchBox dump, nothing in
// the scanning or launching path reads it, and nothing here ever adds
// a catalogue entry to a console's game count.
//
// Ownership is computed, not stored: every time the library loads or
// reloads, each catalogue entry is matched against the games on disk.
// A ROM that appears is owned from that moment; one that is deleted
// stops being owned. What IS stored is the handful of decisions only
// you can make — this match is wrong, I own this anyway, I want this
// one, this one does not count — and those live in collections.json
// beside your favourites.
class CatalogueEntry : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString id READ id CONSTANT)
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QString franchise READ franchise CONSTANT)
    Q_PROPERTY(QString console READ console CONSTANT)
    Q_PROPERTY(QString platform READ platform CONSTANT)
    Q_PROPERTY(int year READ year CONSTANT)
    Q_PROPERTY(QString cover READ cover NOTIFY stateChanged)
    Q_PROPERTY(QString developer READ developer CONSTANT)
    Q_PROPERTY(QString publisher READ publisher CONSTANT)
    // "game", "rerelease", "compilation" or "extra" — see classify()
    // in pegasus-launchbox. Only a game counts toward a collection
    // unless you say otherwise.
    Q_PROPERTY(QString kind READ kind CONSTANT)
    Q_PROPERTY(bool isGame READ isGame CONSTANT)

    Q_PROPERTY(bool owned READ owned NOTIFY stateChanged)
    // True when ownership was decided by hand rather than by finding
    // the ROM, so the interface can say which is which.
    Q_PROPERTY(bool ownedByHand READ ownedByHand NOTIFY stateChanged)
    Q_PROPERTY(bool ownershipOverridden READ ownershipOverridden NOTIFY stateChanged)
    Q_PROPERTY(bool wishlisted READ wishlisted NOTIFY stateChanged)
    // Whether this release counts toward the franchise's completion.
    // A demo disc or a regional re-release is still part of the
    // catalogue, but you may not think of it as one of the games.
    Q_PROPERTY(bool counts READ counts NOTIFY stateChanged)
    Q_PROPERTY(QString matchedGameId READ matchedGameId NOTIFY stateChanged)

public:
    CatalogueEntry(const QJsonObject& json, const QString& franchise,
                   const QString& directory, Covers* covers, QObject* parent = nullptr);

    QString id() const        { return m_id; }
    QString name() const      { return m_name; }
    QString franchise() const { return m_franchise; }
    QString console() const   { return m_console; }
    QString platform() const  { return m_platform; }
    QString key() const       { return m_key; }
    int     year() const      { return m_year; }
    QString cover() const;
    QString developer() const { return m_developer; }
    QString publisher() const { return m_publisher; }
    QString kind() const      { return m_kind; }
    bool isGame() const       { return m_kind == QLatin1String("game"); }

    bool owned() const;
    bool ownedByHand() const  { return m_override == 1; }
    bool ownershipOverridden() const { return m_override >= 0; }
    bool wishlisted() const   { return m_wishlisted; }
    bool counts() const       { return m_counts; }
    QString matchedGameId() const;

    // -1 leave it to the matcher, 0 force not owned, 1 force owned.
    void setOverride(int tri);
    void setWishlisted(bool v);
    void setCounts(bool v);
    void setMatched(Game* g);
    void refreshCover(Game* g);

signals:
    void stateChanged();

private:
    QString m_id, m_name, m_franchise, m_console, m_platform;
    QString m_localCover, m_developer, m_publisher, m_key;
    QString m_kind = QStringLiteral("game");
    int m_year = 0;
    int m_override = -1;
    bool m_wishlisted = false;
    bool m_counts = true;
    QPointer<Game> m_match;
    Covers* m_covers;
};


class EntryListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles { ModelDataRole = Qt::UserRole + 1 };
    explicit EntryListModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setEntries(const QList<CatalogueEntry*>& e);
    const QList<CatalogueEntry*>& entries() const { return m_entries; }
    Q_INVOKABLE CatalogueEntry* get(int i) const;
signals:
    void countChanged();
private:
    QList<CatalogueEntry*> m_entries;
    QList<QMetaObject::Connection> m_entryConnections;
};


// One series, and how far through it you are.
class Franchise : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QObject* games READ gamesObject CONSTANT)
    Q_PROPERTY(int total READ total NOTIFY tallyChanged)
    Q_PROPERTY(int owned READ owned NOTIFY tallyChanged)
    Q_PROPERTY(int missing READ missing NOTIFY tallyChanged)
    Q_PROPERTY(int percent READ percent NOTIFY tallyChanged)
    // The console the series started on, for the rail-style badge.
    Q_PROPERTY(QString console READ console NOTIFY tallyChanged)
    Q_PROPERTY(int firstYear READ firstYear CONSTANT)
    Q_PROPERTY(QString cover READ cover NOTIFY tallyChanged)

public:
    Franchise(const QString& name, const QList<CatalogueEntry*>& games,
              QObject* parent = nullptr);

    QString name() const { return m_name; }
    QObject* gamesObject() { return &m_model; }
    const QList<CatalogueEntry*>& games() const { return m_games; }
    int total() const;
    int owned() const;
    int missing() const { return total() - owned(); }
    int percent() const;
    QString console() const;
    int firstYear() const;
    QString cover() const;

signals:
    void tallyChanged();

private:
    QString m_name;
    QList<CatalogueEntry*> m_games;
    EntryListModel m_model;
};


class FranchiseListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles { ModelDataRole = Qt::UserRole + 1 };
    explicit FranchiseListModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setItems(const QList<Franchise*>& items);
    const QList<Franchise*>& items() const { return m_items; }
    Q_INVOKABLE Franchise* get(int i) const;
signals:
    void countChanged();
private:
    QList<Franchise*> m_items;
};


class Catalogue : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool loaded READ loaded NOTIFY reloaded)
    Q_PROPERTY(QString error READ error NOTIFY reloaded)
    Q_PROPERTY(QString built READ built NOTIFY reloaded)
    Q_PROPERTY(QObject* franchises READ franchisesObject CONSTANT)
    Q_PROPERTY(QObject* all READ allObject CONSTANT)
    Q_PROPERTY(int totalGames READ totalGames NOTIFY tallyChanged)
    Q_PROPERTY(int totalOwned READ totalOwned NOTIFY tallyChanged)
    Q_PROPERTY(int totalMissing READ totalMissing NOTIFY tallyChanged)
    Q_PROPERTY(int totalWishlisted READ totalWishlisted NOTIFY tallyChanged)

public:
    Catalogue(const QString& statePath, Covers* covers = nullptr, QObject* parent = nullptr);

    bool load(const QString& path);
    bool loaded() const { return m_loaded; }
    QString error() const { return m_error; }
    QString built() const { return m_built; }

    QObject* franchisesObject() { return &m_franchises; }
    QObject* allObject() { return &m_all; }

    int totalGames() const;
    int totalOwned() const;
    int totalMissing() const { return totalGames() - totalOwned(); }
    int totalWishlisted() const;

    // Re-decide ownership from what is on disk. Cheap enough to run on
    // every library reload, which is how a newly scanned ROM marks
    // itself owned without anyone asking.
    void matchAgainst(Library* library);

    Q_INVOKABLE void setWishlisted(const QString& id, bool on);
    Q_INVOKABLE void setOwnedByHand(const QString& id, bool on);
    Q_INVOKABLE void clearOverride(const QString& id);
    Q_INVOKABLE void setCounts(const QString& id, bool on);
    Q_INVOKABLE CatalogueEntry* entry(const QString& id) const;

signals:
    void reloaded();
    void tallyChanged();
    void saveFailed();

private:
    void loadState();
    void replaceEntries(const QJsonObject& root, const QString& directory, bool loaded);
    bool updateState(const QString& id, const QHash<QString, bool>& changes);

    QString m_statePath, m_built, m_error;
    Covers* m_covers;
    bool m_loaded = false;
    QList<Franchise*> m_list;
    QList<CatalogueEntry*> m_entries;
    QHash<QString, CatalogueEntry*> m_byId;
    FranchiseListModel m_franchises;
    EntryListModel m_all;
};


// Search, facets and sorting over the catalogue, in C++ for the same
// reason the shelf's filter is: a thousand entries re-filtered in a
// JavaScript loop on every keystroke is felt.
class CatalogueFilterModel : public QSortFilterProxyModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY criteriaChanged)
    Q_PROPERTY(QString console READ console WRITE setConsole NOTIFY criteriaChanged)
    Q_PROPERTY(QString franchise READ franchise WRITE setFranchise NOTIFY criteriaChanged)
    Q_PROPERTY(QString decade READ decade WRITE setDecade NOTIFY criteriaChanged)
    // "" everything, "missing" what you lack, "owned", "wishlist".
    Q_PROPERTY(QString have READ have WRITE setHave NOTIFY criteriaChanged)
    // Off by default: ports, compilations and demo discs are in the
    // catalogue but are not what you set out to collect.
    Q_PROPERTY(bool showExtras READ showExtras WRITE setShowExtras
               NOTIFY criteriaChanged)
    // "year", "title", "console"
    Q_PROPERTY(QString sortMode READ sortMode WRITE setSortMode NOTIFY criteriaChanged)
    Q_PROPERTY(bool sortAscending READ sortAscending WRITE setSortAscending
               NOTIFY criteriaChanged)

public:
    explicit CatalogueFilterModel(QObject* parent = nullptr);

    QString search() const { return m_search; }
    QString console() const { return m_console; }
    QString franchise() const { return m_franchise; }
    QString decade() const { return m_decade; }
    QString have() const { return m_have; }
    QString sortMode() const { return m_sortMode; }
    bool sortAscending() const { return m_ascending; }
    bool showExtras() const { return m_showExtras; }

    void setSearch(const QString& v);
    void setConsole(const QString& v);
    void setFranchise(const QString& v);
    void setDecade(const QString& v);
    void setHave(const QString& v);
    void setSortMode(const QString& v);
    void setSortAscending(bool v);
    void setShowExtras(bool v);

    Q_INVOKABLE CatalogueEntry* get(int row) const;
    // What the filter bar offers, counted against everything else
    // currently selected so a choice that would empty the page is not
    // offered at all.
    Q_INVOKABLE QVariantList consoleOptions() const;
    Q_INVOKABLE QVariantList franchiseOptions() const;
    Q_INVOKABLE QVariantList decadeOptions() const;

signals:
    void countChanged();
    void criteriaChanged();

protected:
    bool filterAcceptsRow(int row, const QModelIndex& parent) const override;
    bool lessThan(const QModelIndex& a, const QModelIndex& b) const override;

private:
    CatalogueEntry* at(int sourceRow) const;
    bool passes(const CatalogueEntry* e, const QString& ignoring) const;
    void bump();

    QString m_search, m_console, m_franchise, m_decade;
    QString m_have = QStringLiteral("missing");
    QString m_sortMode = QStringLiteral("year");
    bool m_ascending = true;
    bool m_showExtras = false;
};

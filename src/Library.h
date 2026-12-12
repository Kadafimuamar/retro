#pragma once
#include <QAbstractListModel>
#include <QList>
#include <QHash>
#include <functional>

class Game;
class Collection;
class QJsonObject;

// Every game, as a model of the objects themselves.
class GameListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles { ModelDataRole = Qt::UserRole + 1 };

    explicit GameListModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setGames(const QList<Game*>& games);
    const QList<Game*>& games() const { return m_games; }
    Q_INVOKABLE Game* get(int i) const;

signals:
    void countChanged();

private:
    QList<Game*> m_games;
};


class CollectionListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles { ModelDataRole = Qt::UserRole + 1 };

    explicit CollectionListModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setItems(const QList<Collection*>& items);
    const QList<Collection*>& items() const { return m_items; }
    Q_INVOKABLE Collection* get(int i) const;

signals:
    void countChanged();

private:
    QList<Collection*> m_items;
};


// Owns the games and collections from a ROM scan or a Pegasus export.
class Library : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool loaded READ loaded NOTIFY reloaded)
    Q_PROPERTY(QString error READ error NOTIFY statusChanged)
    Q_PROPERTY(QString generated READ generated NOTIFY reloaded)

public:
    explicit Library(QObject* parent = nullptr);

    bool load(const QString& path, bool allowLegacyLaunch = false);
    bool loadConfig(const QString& path);
    bool reload();
    bool reloadAsync(std::function<bool()> canApply = {});
    bool native() const { return m_native; }

    bool loaded() const { return m_loaded; }
    QString error() const { return m_error; }
    QString generated() const { return m_generated; }
    QString homePath() const { return m_home; }

    GameListModel* games() { return &m_games; }
    CollectionListModel* collections() { return &m_collections; }
    QList<Game*> gamesOf(const QString& shortName) const;
    Game* byId(const QString& id) const;

signals:
    void reloaded();
    void loadFailed();
    void statusChanged();

private:
    bool apply(const QJsonObject& root, const QString& error);

    GameListModel m_games;
    CollectionListModel m_collections;
    QHash<QString, Game*> m_byId;
    QString m_path, m_error, m_generated, m_home;
    bool m_loaded = false;
    bool m_native = false;
    bool m_allowLegacyLaunch = false;
    bool m_loading = false;
};

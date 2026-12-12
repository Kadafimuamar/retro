#pragma once
#include <QObject>
#include <QDateTime>
#include <QStringList>
#include <QVariantMap>

class Collection;
class Launcher;

// One game.
//
// Exposed to QML as the object itself, not as a bag of model roles. In
// the Pegasus theme a delegate received a wrapper carrying the roles but
// none of the methods, so game.launch() silently did not exist; handing
// QML the real object removes that whole class of problem.
class Game : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString id          READ id          CONSTANT)
    Q_PROPERTY(QString title       READ title       CONSTANT)
    Q_PROPERTY(QString sortBy      READ sortBy      CONSTANT)
    Q_PROPERTY(QString franchise   READ franchise   CONSTANT)
    Q_PROPERTY(QString summary     READ summary     CONSTANT)
    Q_PROPERTY(QString description READ description CONSTANT)
    Q_PROPERTY(QString developer   READ developer   CONSTANT)
    Q_PROPERTY(QString publisher   READ publisher   CONSTANT)
    Q_PROPERTY(QString genre       READ genre       CONSTANT)
    Q_PROPERTY(int     players     READ players     CONSTANT)
    Q_PROPERTY(QDateTime release   READ release     CONSTANT)
    Q_PROPERTY(int     releaseYear READ releaseYear CONSTANT)
    Q_PROPERTY(QString file        READ file        CONSTANT)
    // What set this release apart in its file name — region, revision,
    // disc — when the title was cleaned. "version" is the same, joined
    // for display. "ambiguous" is true when another game on the same
    // console has the same title, so the version must be shown.
    Q_PROPERTY(QStringList tags    READ tags        CONSTANT)
    Q_PROPERTY(QString version     READ version     CONSTANT)
    Q_PROPERTY(bool    ambiguous   READ ambiguous   CONSTANT)
    // When the ROM landed, from the file's own mtime. Not when the
    // game came out — that is release.
    Q_PROPERTY(QDateTime added     READ added       CONSTANT)
    // Roughly how long the game takes to finish, in seconds. 0 when
    // nobody has said — which is not the same as "quick".
    //
    // Two layers: whatever the library knows, and whatever you have
    // typed on the game page. Yours wins, and lives beside the library
    // rather than inside it, for the same reason favourites do — the
    // library is regenerated wholesale and would take yours with it.
    Q_PROPERTY(int timeToBeat READ timeToBeat WRITE setTimeToBeat
               NOTIFY timeToBeatChanged)
    Q_PROPERTY(bool timeToBeatIsYours READ timeToBeatIsYours
               NOTIFY timeToBeatChanged)
    Q_PROPERTY(QString legacyScan READ legacyScan CONSTANT)
    Q_PROPERTY(QVariantMap assets  READ assets      CONSTANT)
    Q_PROPERTY(Collection* collection READ collection CONSTANT)

    // Can this actually be launched, and if not, why. The library knew
    // this all along; it just had nowhere to say it.
    Q_PROPERTY(QString blocked   READ blocked   CONSTANT)
    Q_PROPERTY(bool    playable  READ playable  CONSTANT)

    // Mutable, persisted state.
    Q_PROPERTY(bool favorite  READ favorite  WRITE setFavorite  NOTIFY favoriteChanged)
    Q_PROPERTY(bool completed READ completed WRITE setCompleted NOTIFY completedChanged)
    Q_PROPERTY(int  playCount READ playCount NOTIFY statsChanged)
    Q_PROPERTY(int  playTime  READ playTime  NOTIFY statsChanged)
    Q_PROPERTY(QDateTime lastPlayed READ lastPlayed NOTIFY statsChanged)

public:
    Game(const QJsonObject& json, Collection* collection, QObject* parent = nullptr);

    QString id() const          { return m_id; }
    QString title() const       { return m_title; }
    QString sortBy() const      { return m_sortBy; }
    QString franchise() const   { return m_franchise; }
    QString summary() const     { return m_summary; }
    QString description() const { return m_description; }
    QString developer() const   { return m_developer; }
    QString publisher() const   { return m_publisher; }
    QString genre() const       { return m_genre; }
    int     players() const     { return m_players; }
    QDateTime release() const   { return m_release; }
    int     releaseYear() const { return m_releaseYear; }
    QString file() const        { return m_file; }
    QStringList tags() const    { return m_tags; }
    QString version() const     { return m_tags.join(QStringLiteral(" · ")); }
    bool    ambiguous() const   { return m_ambiguous; }
    void    setAmbiguous(bool v) { m_ambiguous = v; }
    QDateTime added() const     { return m_added; }
    int  timeToBeat() const     { return m_ownTimeToBeat > 0 ? m_ownTimeToBeat
                                                             : m_timeToBeat; }
    bool timeToBeatIsYours() const { return m_ownTimeToBeat > 0; }
    void setTimeToBeat(int seconds);
    const QStringList& launchCommand() const { return m_launchCommand; }
    void setLaunchCommand(const QStringList& command) { m_launchCommand = command; }
    QString legacyScan() const;
    QVariantMap assets() const  { return m_assets; }
    Collection* collection() const { return m_collection; }
    QString blocked() const     { return m_blocked; }
    bool    playable() const    { return m_blocked.isEmpty() && !m_launchCommand.isEmpty(); }

    bool favorite() const       { return m_favorite; }
    bool completed() const      { return m_completed; }
    int  playCount() const      { return m_playCount; }
    int  playTime() const       { return m_playTime; }
    QDateTime lastPlayed() const { return m_lastPlayed; }

    void setFavorite(bool v);
    void setCompleted(bool v);
    void restoreStats(int count, int seconds, const QDateTime& last);
    void restoreTimeToBeat(int seconds);
    int  ownTimeToBeat() const { return m_ownTimeToBeat; }
    void recordSession(int seconds);

    Q_INVOKABLE void launch();

signals:
    void favoriteChanged();
    void completedChanged();
    void statsChanged();
    void timeToBeatChanged();
    void launchRequested(Game* game);

private:
    QString m_id, m_title, m_sortBy, m_franchise, m_summary, m_description;
    QString m_developer, m_publisher, m_genre, m_file, m_blocked;
    QStringList m_launchCommand, m_tags;
    bool m_ambiguous = false;
    int m_players = 1, m_releaseYear = 0, m_timeToBeat = 0, m_ownTimeToBeat = 0;
    QDateTime m_release, m_lastPlayed, m_added;
    QVariantMap m_assets;
    QString m_legacyScan;
    Collection* m_collection = nullptr;
    bool m_favorite = false, m_completed = false;
    int m_playCount = 0, m_playTime = 0;
};

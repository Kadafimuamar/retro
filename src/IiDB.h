#pragma once

#include <QObject>
#include <QPointer>
#include <QUrl>
#include <QVariantList>

class Covers;
class Game;
class QNetworkAccessManager;
class QNetworkReply;

// User-initiated cover selection through the documented iiDB API.
class IiDB : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool hasKey READ hasKey NOTIFY keyChanged)
    Q_PROPERTY(bool selectingTitle READ selectingTitle NOTIFY resultsChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(QString assetType READ assetType WRITE setAssetType NOTIFY assetTypeChanged)

public:
    explicit IiDB(Covers* covers, QObject* parent = nullptr,
                  QNetworkAccessManager* network = nullptr);

    bool busy() const { return m_busy; }
    bool hasKey() const { return !m_key.isEmpty(); }
    bool selectingTitle() const { return m_selectingTitle; }
    QString status() const { return m_status; }
    QVariantList results() const { return m_results; }
    QString assetType() const { return m_assetType; }
    void setAssetType(const QString& type);

    Q_INVOKABLE bool setSessionKey(const QString& key);
    Q_INVOKABLE void searchFor(Game* game, const QString& title);
    Q_INVOKABLE void openTitle(int index);
    Q_INVOKABLE void choose(Game* game, int index);
    Q_INVOKABLE void clear();

signals:
    void busyChanged();
    void keyChanged();
    void statusChanged();
    void resultsChanged();
    void assetTypeChanged();
    void previewChanged(int index, const QString& source);
    void chosen(Game* game, const QString& path);
    void failed(const QString& reason);

private:
    void setBusy(bool busy);
    void setStatus(const QString& status);
    void requestFailed(QNetworkReply* reply);
    void downloadPreview(int index);
    void stop(QNetworkReply*& reply);
    QNetworkReply* get(const QUrl& url, qint64 maxBytes, bool authenticated);

    Covers* m_covers;
    QNetworkAccessManager* m_network;
    QNetworkReply* m_request = nullptr;
    QNetworkReply* m_preview = nullptr;
    QPointer<Game> m_game;
    QVariantList m_results;
    QList<QUrl> m_thumbnails;
    QByteArray m_key;
    QString m_status;
    QString m_assetType = QStringLiteral("iisu_boxart");
    bool m_selectingTitle = false;
    bool m_busy = false;
};

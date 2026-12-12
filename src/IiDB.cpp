#include "IiDB.h"
#include "Covers.h"
#include "Game.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrlQuery>

namespace {

constexpr qint64 maxJsonBytes = 512 * 1024;
constexpr qint64 maxPreviewBytes = 1024 * 1024;
constexpr int maxTitles = 8;
constexpr int maxCovers = 12;

QUrl apiUrl(const QString& path, const QUrlQuery& query)
{
    QUrl url(QStringLiteral("https://iidb-api.iisu.network/api/v1") + path);
    url.setQuery(query);
    return url;
}

QUrl assetUrl(const QJsonValue& value)
{
    const QUrl url(value.toString(), QUrl::StrictMode);
    if (url.isValid() && url.scheme() == QLatin1String("https")
        && url.host() == QLatin1String("assets.iisu.network") && url.port(443) == 443
        && url.userInfo().isEmpty() && !url.path().isEmpty() && !url.hasFragment())
        return url;
    return {};
}

bool successful(const QNetworkReply* reply)
{
    return reply->error() == QNetworkReply::NoError
        && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200;
}

} // namespace

IiDB::IiDB(Covers* covers, QObject* parent, QNetworkAccessManager* network)
    : QObject(parent), m_covers(covers)
    , m_network(network ? network : new QNetworkAccessManager(this))
{
}

bool IiDB::setSessionKey(const QString& key)
{
    const QByteArray bytes = key.trimmed().toUtf8();
    if (bytes.size() > 1024)
        return false;
    for (const auto ch : bytes)
        if (ch < '!' || ch > '~')
            return false;
    if (m_key != bytes) {
        clear();
        m_key = bytes;
        emit keyChanged();
    }
    return !m_key.isEmpty();
}

void IiDB::setAssetType(const QString& type)
{
    if ((type != QLatin1String("iisu_boxart") && type != QLatin1String("boxart"))
        || m_assetType == type)
        return;
    stop(m_request);
    stop(m_preview);
    m_results.clear();
    m_thumbnails.clear();
    m_selectingTitle = false;
    setBusy(false);
    setStatus(QStringLiteral("Search again to see covers of this type."));
    m_assetType = type;
    emit resultsChanged();
    emit assetTypeChanged();
}

void IiDB::searchFor(Game* game, const QString& userTitle)
{
    if (m_busy)
        return;
    clear();
    const QString title = userTitle.trimmed();
    if (!game || title.isEmpty() || title.size() > 200) {
        setStatus(QStringLiteral("Enter a title of up to 200 characters."));
        return;
    }
    if (!hasKey()) {
        setStatus(QStringLiteral("Enter your individual iiDB API key."));
        return;
    }
    m_game = game;
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("q"), QString::fromLatin1(QUrl::toPercentEncoding(title)));
    query.addQueryItem(QStringLiteral("limit"), QString::number(maxTitles));
    query.addQueryItem(QStringLiteral("assets_only"), QStringLiteral("true"));
    auto* reply = get(apiUrl(QStringLiteral("/search/parents"), query), maxJsonBytes, true);
    m_request = reply;
    setBusy(true);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        m_request = nullptr;
        setBusy(false);
        if (!m_game)
            return;
        if (!successful(reply)) {
            requestFailed(reply);
            return;
        }

        const QJsonArray titles = QJsonDocument::fromJson(reply->readAll()).object()
                                      .value("results").toArray();
        for (const QJsonValue& value : titles) {
            const QJsonObject entry = value.toObject();
            const qint64 id = entry.value("parent_id").toInteger();
            const QString name = entry.value("name").toString();
            if (id <= 0 || name.isEmpty())
                continue;
            m_results.append(QVariantMap{
                {QStringLiteral("id"), id},
                {QStringLiteral("title"), name.left(200)},
                {QStringLiteral("platform"), entry.value("primary_platform").toString().left(100)}
            });
            if (m_results.size() >= maxTitles)
                break;
        }
        m_selectingTitle = !m_results.isEmpty();
        setStatus(m_selectingTitle ? QStringLiteral("Select a matching title.")
                                   : QStringLiteral("No matching titles with artwork."));
        emit resultsChanged();
    });
}

void IiDB::openTitle(int index)
{
    if (!m_game || !m_selectingTitle || m_busy || index < 0 || index >= m_results.size())
        return;
    const auto entry = m_results.at(index).toMap();
    const QString title = entry.value(QStringLiteral("title")).toString();
    const qint64 id = entry.value(QStringLiteral("id")).toLongLong();
    if (id <= 0)
        return;

    QUrlQuery query;
    query.addQueryItem(QStringLiteral("asset_type"), m_assetType);
    query.addQueryItem(QStringLiteral("limit"), QString::number(maxCovers));
    const QString path = QStringLiteral("/assets/parents/%1/gallery").arg(id);
    auto* reply = get(apiUrl(path, query), maxJsonBytes, true);
    m_request = reply;
    setBusy(true);
    connect(reply, &QNetworkReply::finished, this, [this, reply, title]() {
        m_request = nullptr;
        setBusy(false);
        if (!m_game)
            return;
        if (!successful(reply)) {
            requestFailed(reply);
            return;
        }

        m_results.clear();
        m_thumbnails.clear();
        m_selectingTitle = false;
        const QJsonArray covers = QJsonDocument::fromJson(reply->readAll()).object()
                                       .value("items").toArray();
        for (const QJsonValue& value : covers) {
            const QJsonObject item = value.toObject();
            const QUrl original = assetUrl(item.value("url"));
            const qint64 size = item.value("file_size_bytes").toInteger();
            if (original.isEmpty() || size > Covers::maxInputBytes)
                continue;
            const QString name = item.value("display_name").toString().left(200);
            m_results.append(QVariantMap{
                {QStringLiteral("title"), name.isEmpty() ? title : name},
                {QStringLiteral("platform"), item.value("platform_name").toString().left(100)},
                {QStringLiteral("region"), item.value("region").toString().left(50)},
                {QStringLiteral("original"), original}
            });
            // iiDB can omit a separate thumbnail. Preview only small originals
            // in that case, under the same host and byte limits as thumbnails.
            const QJsonValue thumb = item.value("thumbnail_url");
            const bool smallOriginal = (thumb.isUndefined() || thumb.isNull())
                && size > 0 && size <= maxPreviewBytes;
            m_thumbnails.append(smallOriginal ? original : assetUrl(thumb));
            if (m_results.size() >= maxCovers)
                break;
        }
        setStatus(m_results.isEmpty() ? QStringLiteral("No covers of this type. Try the other cover type.")
                                      : QStringLiteral("Select a cover to download."));
        emit resultsChanged();
        downloadPreview(0);
    });
}

void IiDB::downloadPreview(int index)
{
    while (index < m_thumbnails.size() && m_thumbnails.at(index).isEmpty())
        ++index;
    if (!m_game || index >= m_thumbnails.size())
        return;
    auto* reply = get(m_thumbnails.at(index), maxPreviewBytes, false);
    m_preview = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, index]() {
        m_preview = nullptr;
        if (successful(reply) && m_game) {
            const QString preview = Covers::previewSource(reply->readAll());
            if (!preview.isEmpty())
                emit previewChanged(index, preview);
        }
        downloadPreview(index + 1);
    });
}

void IiDB::choose(Game* game, int index)
{
    if (!game || game != m_game || m_busy || m_selectingTitle
        || index < 0 || index >= m_results.size())
        return;
    const QUrl original = m_results.at(index).toMap().value(QStringLiteral("original")).toUrl();
    if (original.isEmpty())
        return;
    stop(m_preview);
    auto* reply = get(original, Covers::maxInputBytes, false);
    m_request = reply;
    setBusy(true);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        m_request = nullptr;
        setBusy(false);
        if (!m_game)
            return;
        if (!successful(reply)) {
            emit failed(QStringLiteral("Could not download the iiDB cover."));
            return;
        }
        const QString path = m_covers->write(m_game, reply->readAll());
        if (path.isEmpty())
            emit failed(QStringLiteral("Could not save the iiDB cover."));
        else
            emit chosen(m_game, path);
    });
}

void IiDB::clear()
{
    stop(m_request);
    stop(m_preview);
    m_game.clear();
    m_results.clear();
    m_thumbnails.clear();
    m_selectingTitle = false;
    setBusy(false);
    setStatus({});
    emit resultsChanged();
}

void IiDB::stop(QNetworkReply*& pending)
{
    if (!pending)
        return;
    auto* reply = pending;
    pending = nullptr;
    reply->disconnect(this);
    reply->abort();
    reply->deleteLater();
}

void IiDB::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    emit busyChanged();
}

void IiDB::setStatus(const QString& status)
{
    if (m_status == status)
        return;
    m_status = status;
    emit statusChanged();
}

void IiDB::requestFailed(QNetworkReply* reply)
{
    switch (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()) {
    case 401:
        setSessionKey({});
        setStatus(QStringLiteral("iiDB rejected the key. Enter a valid key to retry."));
        break;
    case 403:
        setStatus(QStringLiteral("iiDB does not allow this operation for your account."));
        break;
    case 429:
        setStatus(QStringLiteral("iiDB's usage limit was reached. Try again later."));
        break;
    default:
        setStatus(QStringLiteral("The iiDB request failed. Check your connection and try again."));
        break;
    }
}

QNetworkReply* IiDB::get(const QUrl& url, qint64 maxBytes, bool authenticated)
{
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::AuthenticationReuseAttribute, QNetworkRequest::Manual);
    request.setRawHeader("User-Agent", "Retro");
    if (authenticated) {
        request.setRawHeader("Accept", "application/json");
        request.setRawHeader("X-API-Key", m_key);
    }
    auto* reply = m_network->get(request);
    reply->setReadBufferSize(maxBytes + 1);
    connect(reply, &QNetworkReply::readyRead, reply, [reply, maxBytes]() {
        if (reply->bytesAvailable() > maxBytes)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    QTimer::singleShot(15000, reply, [reply]() {
        if (!reply->isFinished())
            reply->abort();
    });
    return reply;
}

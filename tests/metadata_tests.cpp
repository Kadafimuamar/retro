#include "Api.h"
#include "Catalogue.h"
#include "Covers.h"
#include "Game.h"
#include "GameFilterModel.h"
#include "IiDB.h"
#include "Launcher.h"
#include "Library.h"
#include "Memory.h"
#include "StateFile.h"

#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QUrlQuery>

class MetadataTests : public QObject {
    Q_OBJECT

private slots:
    void coversProtectImportedFiles();
    void catalogueMatchesConsoleAndKeepsCorrections();
    void catalogueMatchesTidiedAndFileTitles();
    void progressSurvivesMultipleWindowsAndReloads();
    void dynamicGameFiltersFollowProgress();
    void iiDbConsentAndRequestBoundaries();
    void iiDbAccessErrors();
    void iiDbMissingThumbnailsAndRestart();
};

// Keep multiline JSON fixtures out of the moc preprocessor.
#ifndef Q_MOC_RUN
namespace {

bool writeFile(const QString& path, const QByteArray& data)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
}

QByteArray readFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

QByteArray samplePng()
{
    QImage image(16, 24, QImage::Format_RGB32);
    image.fill(Qt::darkCyan);
    image.setText(QStringLiteral("Comment"), QStringLiteral("embedded sample metadata"));
    QBuffer buffer;
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return buffer.data();
}

class SampleReply : public QNetworkReply {
public:
    SampleReply(const QNetworkRequest& request, QByteArray body, int status, QObject* parent)
        : QNetworkReply(parent)
    {
        setRequest(request);
        setUrl(request.url());
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, status);
        m_buffer.setData(std::move(body));
        m_buffer.open(QIODevice::ReadOnly);
        open(QIODevice::ReadOnly);
        QTimer::singleShot(0, this, [this]() {
            if (isFinished())
                return;
            emit readyRead();
            if (!isFinished()) {
                setFinished(true);
                emit finished();
            }
        });
    }

    void abort() override
    {
        if (isFinished())
            return;
        setError(QNetworkReply::OperationCanceledError, QStringLiteral("Canceled fixture reply"));
        setFinished(true);
        emit finished();
    }

    qint64 bytesAvailable() const override
    {
        return m_buffer.bytesAvailable() + QNetworkReply::bytesAvailable();
    }

protected:
    qint64 readData(char* data, qint64 maxSize) override { return m_buffer.read(data, maxSize); }

private:
    QBuffer m_buffer;
};

class SampleNetwork : public QNetworkAccessManager {
public:
    QList<QNetworkRequest> requests;
    int status = 200;
    QByteArray gallery = R"({"items":[
        {"url":"https://example.org/unrecognised.png"},
        {"url":"https://assets.iisu.network/sample.png",
         "thumbnail_url":"https://assets.iisu.network/preview.png",
         "display_name":"Sample art","file_size_bytes":1200}
    ]})";

protected:
    QNetworkReply* createRequest(Operation, const QNetworkRequest& request, QIODevice*) override
    {
        requests.append(request);
        const auto path = request.url().path();
        QByteArray result;
        if (path == QLatin1String("/api/v1/search/parents")) {
            result = R"({"results":[{"parent_id":7,"name":"Sample Game","primary_platform":"Fixture"}]})";
        } else if (path == QLatin1String("/api/v1/assets/parents/7/gallery")) {
            result = gallery;
        } else if (path == QLatin1String("/sample.png") || path == QLatin1String("/preview.png")) {
            result = samplePng();
        }
        return new SampleReply(request, result, status, this);
    }
};

} // namespace

void MetadataTests::coversProtectImportedFiles()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString source = temp.filePath(QStringLiteral("Sample # Cover.png"));
    const QByteArray original = samplePng();
    QVERIFY(!original.isEmpty());
    QVERIFY(writeFile(source, original));
    Covers covers(temp.filePath(QStringLiteral("config/covers")));
    Game game(QJsonObject{{"id", "../../../sample"}, {"artDir", temp.path()}}, nullptr);
    QCOMPARE(covers.localPreviewUrl(QUrl::fromLocalFile(source)), QUrl::fromLocalFile(source));
    const QString invalid = temp.filePath(QStringLiteral("vector.png"));
    QVERIFY(writeFile(invalid, "<svg xmlns=\"http://www.w3.org/2000/svg\"/>"));
    QVERIFY(covers.localPreviewUrl(QUrl::fromLocalFile(invalid)).isEmpty());

    const QString stored = covers.apply(&game, QUrl::fromLocalFile(source));
    QVERIFY(!stored.isEmpty());
    QCOMPARE(QFileInfo(stored).absolutePath(), temp.filePath(QStringLiteral("config/covers")));
    QCOMPARE(QUrl(covers.urlFor(&game)).toLocalFile(), stored);
    const QImage saved(stored);
    QCOMPARE(saved.size(), QSize(16, 24));
    QVERIFY(saved.text(QStringLiteral("Comment")).isEmpty());

    const QString firstUrl = covers.urlFor(&game);
    QCOMPARE(covers.write(&game, original), stored);
    QVERIFY(covers.urlFor(&game) != firstUrl);
    QVERIFY(covers.write(&game, "invalid image").isEmpty());
    QCOMPARE(QImage(stored).size(), saved.size());
    QCOMPARE(readFile(source), original);
    QVERIFY(writeFile(stored, "<svg/>"));
    QVERIFY(covers.urlFor(&game).isEmpty());
    QVERIFY(covers.reset(&game));
    QVERIFY(!QFile::exists(stored));
    QCOMPARE(readFile(source), original);

    QVERIFY(QFile::link(source, stored));
    QVERIFY(covers.apply(&game, QUrl::fromLocalFile(source)).isEmpty());
    QVERIFY(!covers.reset(&game));
    QCOMPARE(readFile(source), original);
}

void MetadataTests::catalogueMatchesConsoleAndKeepsCorrections()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString path = temp.filePath(QStringLiteral("catalogue.json"));
    const QString state = temp.filePath(QStringLiteral("collections.json"));
    const QString image = temp.filePath(QStringLiteral("cover.png"));
    QVERIFY(writeFile(image, samplePng()));
    QVERIFY(writeFile(path, R"({"franchises":{"Sample":[
        {"id":"blue","name":"Demo Race","console":"a","cover":"cover.png"},
        {"id":"red","name":"Demo Race","console":"b","cover":"https://example.org/remote.png"},
        {"id":"extra","name":"Bonus Disc","console":"a","kind":"extra"}
    ]}})"));
    QVERIFY(writeFile(state, R"({"wishlist":["absent"],"extension":{"keep":true}})"));
    const QString gamePath = temp.filePath(QStringLiteral("library.json"));
    QVERIFY(writeFile(gamePath, R"json({"collections":[{"shortname":"a","name":"Console A"}],"games":[
        {"id":"rom","title":"Démo Race (Test)","collection":"a","file":"race.sample"}
    ]})json"));

    Library library;
    QVERIFY(library.load(gamePath, false));
    Catalogue first(state);
    Catalogue second(state);
    QVERIFY(first.load(path));
    QVERIFY(second.load(path));
    first.matchAgainst(&library);
    QVERIFY(first.entry(QStringLiteral("blue"))->owned());
    QCOMPARE(first.entry(QStringLiteral("blue"))->matchedGameId(), QStringLiteral("rom"));
    QCOMPARE(QUrl(first.entry(QStringLiteral("blue"))->cover()).toLocalFile(), image);
    QVERIFY(!first.entry(QStringLiteral("red"))->owned());
    QVERIFY(first.entry(QStringLiteral("red"))->cover().isEmpty());

    first.setWishlisted(QStringLiteral("red"), true);
    second.setCounts(QStringLiteral("extra"), true);
    second.setOwnedByHand(QStringLiteral("red"), true);
    QVERIFY(first.load(path));
    first.matchAgainst(&library);
    QVERIFY(first.entry(QStringLiteral("red"))->wishlisted());
    QVERIFY(first.entry(QStringLiteral("red"))->ownedByHand());
    QVERIFY(first.entry(QStringLiteral("extra"))->counts());
    QCOMPARE(first.totalGames(), 3);

    QJsonObject merged;
    QVERIFY(StateFile::read(state, merged));
    QVERIFY(merged.value("wishlist").toArray().contains(QStringLiteral("absent")));
    QVERIFY(merged.value("extension").toObject().value("keep").toBool());

    const QByteArray malformed = "{not JSON";
    QVERIFY(writeFile(state, malformed));
    QSignalSpy saveFailed(&first, &Catalogue::saveFailed);
    first.clearOverride(QStringLiteral("red"));
    QCOMPARE(saveFailed.count(), 1);
    QCOMPARE(readFile(state), malformed);
    QVERIFY(first.entry(QStringLiteral("red"))->ownedByHand());
}

void MetadataTests::catalogueMatchesTidiedAndFileTitles()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QVERIFY(QDir(temp.path()).mkpath(QStringLiteral("roms")));
    QVERIFY(writeFile(temp.filePath(QStringLiteral("roms/Lantern Keeper, The (Europe).nes")), "x"));
    QVERIFY(writeFile(temp.filePath(QStringLiteral("roms/Kite, The (USA).nes")), "x"));
    const QString config = temp.filePath(QStringLiteral("library.json"));
    QVERIFY(writeFile(config, R"({"systems":[{"id":"nes","name":"NES","directory":"roms","extensions":["nes"]}]})"));
    // One entry written as the box reads, one as a dump set names it.
    const QString path = temp.filePath(QStringLiteral("catalogue.json"));
    QVERIFY(writeFile(path, R"({"franchises":{"Sample":[
        {"id":"lantern","name":"The Lantern Keeper","console":"nes"},
        {"id":"kite","name":"Kite, The","console":"nes"}
    ]}})"));

    Library library;
    QVERIFY2(library.loadConfig(config), qPrintable(library.error()));
    Catalogue catalogue(temp.filePath(QStringLiteral("collections.json")));
    QVERIFY(catalogue.load(path));
    catalogue.matchAgainst(&library);
    QVERIFY(catalogue.entry(QStringLiteral("lantern"))->owned());
    QVERIFY(catalogue.entry(QStringLiteral("kite"))->owned());
}

void MetadataTests::progressSurvivesMultipleWindowsAndReloads()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString exportPath = temp.filePath(QStringLiteral("library.json"));
    const QByteArray library = R"({"collections":[],"games":[{"id":"race","title":"Demo Race"}]})";
    QVERIFY(writeFile(exportPath, library));
    Api first(exportPath, temp.path(), {}, false);
    Api second(exportPath, temp.path(), {}, false);
    auto* gameFirst = first.library()->byId(QStringLiteral("race"));
    auto* gameSecond = second.library()->byId(QStringLiteral("race"));
    QVERIFY(gameFirst && gameSecond);
    gameFirst->setFavorite(true);
    gameSecond->setCompleted(true);
    gameSecond->setTimeToBeat(900);
    auto* firstLauncher = first.findChild<Launcher*>();
    auto* secondLauncher = second.findChild<Launcher*>();
    QVERIFY(firstLauncher && secondLauncher);
    gameFirst->recordSession(20);
    emit firstLauncher->finished(gameFirst, 20);
    gameSecond->recordSession(30);
    emit secondLauncher->finished(gameSecond, 30);
    QVERIFY(writeFile(exportPath, R"({"collections":[],"games":[]})"));
    QVERIFY(first.reload());
    QCOMPARE(first.library()->games()->rowCount(), 0);
    QVERIFY(writeFile(exportPath, library));
    QVERIFY(first.reload());
    gameFirst = first.library()->byId(QStringLiteral("race"));
    QVERIFY(gameFirst);
    QVERIFY(gameFirst->favorite());
    QVERIFY(gameFirst->completed());
    QCOMPARE(gameFirst->timeToBeat(), 900);
    QCOMPARE(gameFirst->playCount(), 2);
    QCOMPARE(gameFirst->playTime(), 50);

    gameFirst->setTimeToBeat(0);
    QVERIFY(second.reload());
    QCOMPARE(second.library()->byId(QStringLiteral("race"))->timeToBeat(), 0);
    QVERIFY(writeFile(exportPath, "corrupt"));
    QVERIFY(!second.reload());
    QCOMPARE(second.library()->games()->rowCount(), 1);
}

void MetadataTests::dynamicGameFiltersFollowProgress()
{
    Game game(QJsonObject{{"id", "abc"}, {"title", "Fixture"}}, nullptr);
    GameListModel source;
    source.setGames({&game});
    GameFilterModel favourites;
    favourites.setSourceModel(&source);
    favourites.setFavouritesOnly(true);
    QCOMPARE(favourites.rowCount(), 0);
    game.setFavorite(true);
    QCOMPARE(favourites.rowCount(), 1);
    game.setFavorite(false);
    QCOMPARE(favourites.rowCount(), 0);

    GameFilterModel recent;
    recent.setSourceModel(&source);
    recent.setPlayedOnly(true);
    QCOMPARE(recent.rowCount(), 0);
    game.recordSession(20);
    QCOMPARE(recent.rowCount(), 1);
}

void MetadataTests::iiDbConsentAndRequestBoundaries()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    Covers covers(temp.filePath(QStringLiteral("covers")));
    SampleNetwork network;
    IiDB iidb(&covers, nullptr, &network);
    Game game(QJsonObject{{"id", "sample"}}, nullptr);
    QSignalSpy previews(&iidb, &IiDB::previewChanged);
    QSignalSpy chosen(&iidb, &IiDB::chosen);

    iidb.searchFor(&game, QStringLiteral("Sample"));
    QVERIFY(network.requests.isEmpty());
    QVERIFY(!iidb.setSessionKey(QStringLiteral("invalid key")));
    QVERIFY(iidb.setSessionKey(QStringLiteral("sample-session-key")));
    QVERIFY(network.requests.isEmpty());
    iidb.searchFor(&game, QStringLiteral("Name + Demo & Test"));
    QTRY_VERIFY(!iidb.busy());
    QCOMPARE(network.requests.size(), 1);
    QCOMPARE(iidb.results().size(), 1);
    QVERIFY(iidb.selectingTitle());

    iidb.openTitle(0);
    QTRY_VERIFY(!iidb.busy());
    QCOMPARE(iidb.results().size(), 1);
    QVERIFY(!iidb.selectingTitle());
    QTRY_COMPARE(previews.count(), 1);
    QCOMPARE(network.requests.size(), 3);
    QVERIFY(previews.first().at(1).toString().startsWith(QLatin1String("data:image/png;base64,")));

    iidb.choose(&game, 0);
    QTRY_COMPARE(chosen.count(), 1);
    QCOMPARE(network.requests.size(), 4);
    QVERIFY(covers.has(&game));
    for (const auto& request : network.requests) {
        const bool isApi = request.url().host() == QLatin1String("iidb-api.iisu.network");
        QCOMPARE(request.url().scheme(), QStringLiteral("https"));
        QCOMPARE(request.rawHeader("X-API-Key"), isApi ? QByteArray("sample-session-key") : QByteArray());
        QCOMPARE(request.attribute(QNetworkRequest::RedirectPolicyAttribute).toInt(),
                 int(QNetworkRequest::ManualRedirectPolicy));
    }
    QCOMPARE(QUrlQuery(network.requests.first().url()).queryItemValue(QStringLiteral("q"), QUrl::FullyDecoded),
             QStringLiteral("Name + Demo & Test"));
}

void MetadataTests::iiDbAccessErrors()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    Covers covers(temp.path());
    SampleNetwork network;
    IiDB iidb(&covers, nullptr, &network);
    Game game(QJsonObject{{"id", "sample"}}, nullptr);
    QVERIFY(iidb.setSessionKey(QStringLiteral("fixture-only")));
    network.status = 403;
    iidb.searchFor(&game, QStringLiteral("Sample"));
    QTRY_VERIFY(!iidb.busy());
    QVERIFY(iidb.hasKey());
    QVERIFY(iidb.results().isEmpty());
    QVERIFY(iidb.status().contains(QStringLiteral("account")));

    network.status = 200;
    iidb.searchFor(&game, QStringLiteral("Sample"));
    QTRY_VERIFY(iidb.selectingTitle());
    network.status = 401;
    iidb.openTitle(0);
    QTRY_VERIFY(!iidb.busy());
    QVERIFY(!iidb.hasKey());
    QVERIFY(!iidb.selectingTitle());
    QVERIFY(iidb.results().isEmpty());
    iidb.openTitle(0);
    QCOMPARE(network.requests.size(), 3);
}

void MetadataTests::iiDbMissingThumbnailsAndRestart()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString path = temp.filePath(QStringLiteral("library.json"));
    QVERIFY(writeFile(path, R"({"collections":[],"games":[{"id":"sample","title":"Sample"}]})"));
    QString stored;
    {
        Api api(path, temp.path(), {}, false);
        auto* game = api.library()->byId(QStringLiteral("sample"));
        auto* covers = api.findChild<Covers*>();
        auto* session = api.findChild<IiDB*>();
        QVERIFY(game && covers && session);
        QVERIFY(session->setSessionKey(QStringLiteral("fixture-only")));
        SampleNetwork network;
        network.gallery = R"({"items":[
            {"url":"https://assets.iisu.network/large.png","file_size_bytes":1048577},
            {"url":"https://assets.iisu.network/unknown.png"},
            {"url":"https://assets.iisu.network/rejected.png","file_size_bytes":1200,
             "thumbnail_url":"https://example.org/bad.png"},
            {"url":"https://assets.iisu.network/sample.png","file_size_bytes":1200}
        ]})";
        IiDB iidb(covers, nullptr, &network);
        QSignalSpy previews(&iidb, &IiDB::previewChanged);
        QSignalSpy chosen(&iidb, &IiDB::chosen);
        QVERIFY(iidb.setSessionKey(QStringLiteral("fixture-only")));
        iidb.searchFor(game, QStringLiteral("Sample"));
        QTRY_VERIFY(iidb.selectingTitle());
        iidb.openTitle(0);
        QTRY_COMPARE(previews.count(), 1);
        QCOMPARE(previews.first().first().toInt(), 3);
        QCOMPARE(network.requests.size(), 3);
        QCOMPARE(network.requests.last().url().path(), QStringLiteral("/sample.png"));
        QVERIFY(!network.requests.last().hasRawHeader("X-API-Key"));
        iidb.choose(game, 3);
        QTRY_COMPARE(chosen.count(), 1);
        stored = chosen.first().at(1).toString();
        QVERIFY(!stored.isEmpty());
        api.saveState();
    }

    Api reopened(path, temp.path(), {}, false);
    auto* game = reopened.library()->byId(QStringLiteral("sample"));
    auto* covers = reopened.findChild<Covers*>();
    auto* iidb = reopened.findChild<IiDB*>();
    QVERIFY(game && covers && iidb);
    QVERIFY(!iidb->hasKey());
    QCOMPARE(QUrl(covers->urlFor(game)).toLocalFile(), stored);
    QCOMPARE(QImage(stored).pixelColor(0, 0), QColor(Qt::darkCyan));
}

QTEST_MAIN(MetadataTests)
#include "metadata_tests.moc"
#endif

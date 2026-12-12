#include "Collection.h"
#include "Game.h"
#include "Launcher.h"
#include "Library.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>
#include <QUrl>
#include <sys/stat.h>

namespace {

bool writeFile(const QString& path, const QByteArray& data)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.flush();
}

bool writeJson(const QString& path, const QJsonObject& object)
{
    return writeFile(path, QJsonDocument(object).toJson());
}

QJsonObject systemConfig(const QString& directory)
{
    return {
        { "id", "nes" }, { "name", "Test console" }, { "directory", directory },
        { "extensions", QJsonArray{ ".NES" } }
    };
}

bool writeConfig(const QString& path, const QJsonObject& system)
{
    return writeJson(path, { { "systems", QJsonArray{ system } } });
}

int runEmulatorProbe(const QStringList& args)
{
    if (args.size() < 3)
        return 2;
    if (args.at(2) == QStringLiteral("fail"))
        return 7;
    return writeJson(args.at(2), {
        { "arguments", QJsonArray::fromStringList(args.mid(3)) },
        { "directory", QDir::currentPath() }
    }) ? 0 : 1;
}

} // namespace

class LibraryTests : public QObject {
    Q_OBJECT

private slots:
    void scanRelativeDirectories();
    void applyAsyncRefreshOnTheModelThread();
    void rejectInvalidConfiguration_data();
    void rejectInvalidConfiguration();
    void readLegacyMetadataWithoutRunningItsCommand();
    void legacyArtworkAndLaunchBlocks();
    void legacyCommandArguments();
    void emulatorArgumentsArePassedLiterally();
    void launchFailuresAreReported();
};

void LibraryTests::scanRelativeDirectories()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QDir root(temp.path());
    QVERIFY(root.mkpath("ROMs/nested"));
    QVERIFY(root.mkpath("external"));
    const QString game = root.filePath("ROMs/nested/Paper Comet #1.NES");
    const QString outside = root.filePath("external/Outside.nes");
    QVERIFY(writeFile(game, "synthetic game"));
    QVERIFY(writeFile(root.filePath("ROMs/nested/save.sav"), "synthetic save"));
    QVERIFY(writeFile(outside, "unselected game"));
    QVERIFY(QFile::link(outside, root.filePath("ROMs/Link.nes")));
    QVERIFY(QFile::link(root.filePath("external"), root.filePath("ROMs/LinkDir")));

    Library library;
    const QString config = root.filePath("library.json");
    QSignalSpy failed(&library, &Library::loadFailed);
    QSignalSpy refreshed(&library, &Library::reloaded);
    QVERIFY(!library.loadConfig(config));
    QVERIFY(library.error().contains(config));
    QVERIFY(!library.loaded());
    QCOMPARE(failed.count(), 1);

    QVERIFY(writeConfig(config, systemConfig("ROMs")));
    QVERIFY2(library.reload(), qPrintable(library.error()));
    QVERIFY(library.native());
    QVERIFY(library.loaded());
    QCOMPARE(refreshed.count(), 1);
    QCOMPARE(library.collections()->rowCount(), 1);
    QCOMPARE(library.collections()->get(0)->count(), 1);
    QCOMPARE(library.games()->rowCount(), 1);
    Game* scanned = library.games()->get(0);
    QCOMPARE(scanned->file(), game);
    QCOMPARE(scanned->title(), QStringLiteral("Paper Comet #1"));
    QVERIFY(scanned->added().isValid());
    QVERIFY(!scanned->playable());
    QVERIFY(scanned->blocked().contains("emulator"));
    const QString id = scanned->id();

    // An unavailable disk or a mistaken edit should keep the previous shelf.
    QVERIFY(writeConfig(config, systemConfig("missing")));
    QVERIFY(!library.reload());
    QCOMPARE(library.byId(id), scanned);
    QCOMPARE(refreshed.count(), 1);
    QCOMPARE(failed.count(), 2);

    QVERIFY(root.rename("ROMs", "Games elsewhere"));
    QVERIFY(writeConfig(config, systemConfig("Games elsewhere")));
    QVERIFY2(library.reload(), qPrintable(library.error()));
    QCOMPARE(refreshed.count(), 2);
    QCOMPARE(library.games()->rowCount(), 1);
    QCOMPARE(library.games()->get(0)->id(), id);
    QVERIFY(QFile::exists(root.filePath("Games elsewhere/nested/save.sav")));

    QVERIFY(writeFile(root.filePath("Games elsewhere/New.nes"), "synthetic game"));
    QVERIFY2(library.reload(), qPrintable(library.error()));
    QCOMPARE(library.games()->rowCount(), 2);
}

void LibraryTests::applyAsyncRefreshOnTheModelThread()
{
    const QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString config = temp.filePath("library.json");
    QVERIFY(writeConfig(config, systemConfig(".")));
    Library library;
    QVERIFY(library.loadConfig(config));
    QCOMPARE(library.games()->rowCount(), 0);
    QVERIFY(writeFile(temp.filePath("New.nes"), "synthetic ROM"));

    QSignalSpy failed(&library, &Library::loadFailed);
    QSignalSpy refreshed(&library, &Library::reloaded);
    QVERIFY(library.reloadAsync([]() { return false; }));
    QVERIFY(!library.reload());
    QTRY_COMPARE(failed.count(), 1);
    QCOMPARE(library.games()->rowCount(), 0);
    QCOMPARE(refreshed.count(), 0);

    QThread* callbackThread = nullptr;
    QVERIFY(library.reloadAsync([&callbackThread]() {
        callbackThread = QThread::currentThread();
        return true;
    }));
    QTRY_COMPARE(refreshed.count(), 1);
    QCOMPARE(callbackThread, library.thread());
    QCOMPARE(library.games()->rowCount(), 1);
    QVERIFY(library.error().isEmpty());
}

void LibraryTests::rejectInvalidConfiguration_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::newRow("malformed") << QByteArray("{[");
    QTest::newRow("missing systems") << QByteArray("{}");
    const auto json = [](const QJsonArray& systems) {
        return QJsonDocument(QJsonObject{ { "systems", systems } }).toJson();
    };
    const QJsonObject valid = systemConfig(".");
    QTest::newRow("duplicate IDs") << json({ valid, valid });
    QJsonObject invalid = valid;
    invalid.insert("id", "../nes");
    QTest::newRow("invalid ID") << json({ invalid });
    invalid = valid;
    invalid.insert("extensions", QJsonArray{ "*" });
    QTest::newRow("wildcard extensions") << json({ invalid });
    invalid = valid;
    invalid.insert("emulator", QJsonObject{ { "program", "emulator" }, { "arguments", "--run {file.path}" } });
    QTest::newRow("arguments as shell string") << json({ invalid });
    invalid.insert("emulator", QJsonObject{ { "program", "./emulator" } });
    QTest::newRow("relative emulator path") << json({ invalid });
}

void LibraryTests::rejectInvalidConfiguration()
{
    QFETCH(QByteArray, json);
    const QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString config = temp.filePath("library.json");
    QVERIFY(writeFile(config, json));
    Library library;
    QVERIFY(!library.loadConfig(config));
    QVERIFY(!library.error().isEmpty());
    QCOMPARE(library.games()->rowCount(), 0);
}

void LibraryTests::readLegacyMetadataWithoutRunningItsCommand()
{
    const QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString path = temp.filePath("export.json");
    QVERIFY(QDir(temp.path()).mkdir("images"));
    QImage image(4, 4, QImage::Format_RGB32);
    image.fill(Qt::blue);
    QVERIFY(image.save(temp.filePath("images/NES#1.png")));
    QVERIFY(image.save(temp.filePath("images/Cover #1.png")));
    QVERIFY(image.save(temp.filePath("images/screen?.png")));
    QVERIFY(writeFile(temp.filePath("images/vector.png"), "<svg xmlns=\"http://www.w3.org/2000/svg\"/>"));
    const QByteArray pipe = QFile::encodeName(temp.filePath("images/pipe.png"));
    QCOMPARE(::mkfifo(pipe.constData(), 0600), 0);
    const QJsonObject collection{ { "shortname", "nes" }, { "icon", "images/NES#1.png" } };
    const QJsonObject record{
        { "id", "legacy-game" }, { "collection", "nes" }, { "title", "Paper Comet" },
        { "file", "Paper Comet.nes" }, { "release", "1989-06-05" }, { "players", -1 },
        { "launch", "emulator --file \"{file.path}\"" }, { "timeToBeat", -50 },
        { "assets", QJsonObject{
            { "boxFront", "images/Cover #1.png" }, { "autoCover", "https://example.com/cover.png" },
            { "boxArt", "images/pipe.png" }, { "logo", "images/vector.png" },
            { "screenshots", QJsonArray{ "file://network.example/image.png", "images/screen?.png" } }
        } }
    };
    QJsonObject document{ { "collections", QJsonArray{ collection } }, { "games", QJsonArray{ record } } };
    QVERIFY(writeJson(path, document));

    Library library;
    QVERIFY2(library.load(path), qPrintable(library.error()));
    QVERIFY(!library.native());
    Game* imported = library.byId("legacy-game");
    QVERIFY(imported);
    QCOMPARE(imported->file(), temp.filePath("Paper Comet.nes"));
    QCOMPARE(imported->releaseYear(), 1989);
    QCOMPARE(imported->players(), 1);
    QCOMPARE(imported->timeToBeat(), 0);
    QVERIFY(!imported->playable());
    QVERIFY(imported->launchCommand().isEmpty());
    const QVariantMap assets = imported->assets();
    QCOMPARE(QUrl(assets.value("boxFront").toString()).toLocalFile(), temp.filePath("images/Cover #1.png"));
    QVERIFY(assets.value("autoCover").toString().isEmpty());
    QVERIFY(assets.value("boxArt").toString().isEmpty());
    QVERIFY(assets.value("logo").toString().isEmpty());
    const QStringList shots = assets.value("screenshots").toStringList();
    QCOMPARE(shots.size(), 1);
    QCOMPARE(QUrl(shots.first()).toLocalFile(), temp.filePath("images/screen?.png"));
    QCOMPARE(QUrl(library.collections()->get(0)->icon()).toLocalFile(), temp.filePath("images/NES#1.png"));

    const bool trusted = library.load(path, true);
    QVERIFY2(trusted, qPrintable(library.error()));
    imported = library.byId("legacy-game");
    QVERIFY(imported->playable());
    QCOMPARE(imported->launchCommand(), (QStringList{ "emulator", "--file", "{file.path}" }));

    document.insert("games", QJsonArray{ record, record });
    QVERIFY(writeJson(path, document));
    QVERIFY(!library.reload());
    QCOMPARE(library.byId("legacy-game"), imported);
}

void LibraryTests::legacyArtworkAndLaunchBlocks()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    QImage image(12, 16, QImage::Format_RGB32);
    image.fill(Qt::blue);
    QVERIFY(image.save(temp.filePath("auto.png")));
    QVERIFY(image.save(temp.filePath("scan.png"), "JPEG"));
    QVERIFY(writeFile(temp.filePath("fake.png"), "<svg/>"));
    const QString path = temp.filePath("library.json");
    QVERIFY(writeFile(path, R"({
        "collections": [],
        "games": [
            {"id":"one", "file":"one.nes", "launch":"app {file.path}",
             "assets":{"boxFront":"missing.png","autoCover":"auto.png","boxArt":"scan.png"}},
            {"id":"two", "file":"two.nes", "launch":"app {file.path}", "blocked":"Needs BIOS",
             "assets":{"boxArt":"fake.png"}, "legacyScan":"scan.png"}
        ]
    })"));
    Library library;
    QVERIFY(library.load(path, true));
    Game* first = library.byId("one");
    Game* second = library.byId("two");
    QVERIFY(first && second);
    QVERIFY(first->playable());
    QVERIFY(!second->playable());
    QCOMPARE(second->blocked(), QStringLiteral("Needs BIOS"));
    QVERIFY(second->launchCommand().isEmpty());
    QCOMPARE(QUrl(first->assets().value("boxFront").toString()).toLocalFile(), temp.filePath("auto.png"));
    QVERIFY(first->assets().value("boxArt").toString().isEmpty());
    const QString scan = first->legacyScan();
    QVERIFY(scan.startsWith("data:image/jpeg;base64,"));
    QCOMPARE(QImage::fromData(QByteArray::fromBase64(scan.section(',', 1).toLatin1()), "JPEG").size(), image.size());
    QVERIFY(second->legacyScan().isEmpty());
    QVERIFY(library.reload());
    QVERIFY(library.byId("one")->playable());
    QVERIFY(!library.byId("two")->playable());
}

void LibraryTests::legacyCommandArguments()
{
    QCOMPARE(tokenizeCommand(QStringLiteral("emulator 'space here' escaped\\ path \"quote\\\"d\" \"\" '$NO_EXPANSION'")),
             (QStringList{ "emulator", "space here", "escaped path", "quote\"d", "", "$NO_EXPANSION" }));
    QVERIFY(tokenizeCommand(QStringLiteral("emulator 'unterminated")).isEmpty());
    QVERIFY(tokenizeCommand(QStringLiteral("emulator trailing\\")).isEmpty());
}

void LibraryTests::emulatorArgumentsArePassedLiterally()
{
    const QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString name = QStringLiteral("Paper {file.dir} #1 ' ;.nes");
    const QString rom = temp.filePath(name);
    const QString output = temp.filePath("argument record.json");
    const QString config = temp.filePath("library.json");
    QVERIFY(writeFile(rom, "synthetic ROM"));
    QJsonObject system = systemConfig(".");
    system.insert("emulator", QJsonObject{
        { "program", QCoreApplication::applicationFilePath() },
        { "arguments", QJsonArray{ "--emulator-probe", output, "{file.path}",
                                   "--name={file.name}", "{file.basename}", "{file.dir}", "" } }
    });
    QVERIFY(writeConfig(config, system));

    Library library;
    QVERIFY2(library.loadConfig(config), qPrintable(library.error()));
    Game* game = library.games()->get(0);
    QVERIFY(game && game->playable());
    Launcher launcher;
    QSignalSpy finished(&launcher, &Launcher::finished);
    QSignalSpy failed(&launcher, &Launcher::errorOccurred);
    launcher.launch(game);
    QTRY_COMPARE(finished.count(), 1);
    QCOMPARE(failed.count(), 0);
    QVERIFY(!launcher.running());

    QFile result(output);
    QVERIFY(result.open(QIODevice::ReadOnly));
    const QJsonObject data = QJsonDocument::fromJson(result.readAll()).object();
    QCOMPARE(data.value("directory").toString(), temp.path());
    QCOMPARE(data.value("arguments").toArray(), (QJsonArray{
        rom, QStringLiteral("--name=") + name, QFileInfo(rom).completeBaseName(), temp.path(), ""
    }));
    QFile original(rom);
    QVERIFY(original.open(QIODevice::ReadOnly));
    QCOMPARE(original.readAll(), QByteArray("synthetic ROM"));
}

void LibraryTests::launchFailuresAreReported()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString rom = temp.filePath("Test.nes");
    QVERIFY(writeFile(rom, "synthetic ROM"));
    Game game(QJsonObject{ { "file", rom } }, nullptr);
    Launcher launcher;
    QSignalSpy failed(&launcher, &Launcher::errorOccurred);
    QSignalSpy finished(&launcher, &Launcher::finished);

    game.setLaunchCommand({ temp.filePath("absent-emulator") });
    launcher.launch(&game);
    QCOMPARE(failed.count(), 1);
    QVERIFY(failed.last().at(0).toString().contains("executable"));

    game.setLaunchCommand({ QCoreApplication::applicationFilePath(), "--emulator-probe", "fail" });
    launcher.launch(&game);
    QTRY_COMPARE(failed.count(), 2);
    QVERIFY(failed.last().at(0).toString().contains("status 7"));
    QCOMPARE(finished.count(), 0);
    QCOMPARE(game.playCount(), 0);

    QVERIFY(QFile::remove(rom));
    launcher.launch(&game);
    QCOMPARE(failed.count(), 3);
    QVERIFY(failed.last().at(0).toString().contains("ROM file"));
    QVERIFY(!launcher.running());
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    const QStringList arguments = app.arguments();
    if (arguments.value(1) == QStringLiteral("--emulator-probe"))
        return runEmulatorProbe(arguments);
    LibraryTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "library_tests.moc"

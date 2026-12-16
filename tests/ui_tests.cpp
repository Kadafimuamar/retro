#include "Api.h"
#include "Catalogue.h"
#include "Covers.h"
#include "Library.h"
#include "Frontend.h"
#include "Memory.h"

#include <QFile>
#include <QImage>
#include <QQmlComponent>
#include <QScopedPointer>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>

class UiTests : public QObject {
    Q_OBJECT

private slots:
    void shelfNavigation();
    void legacyCoverBackend();
    void recentlyAddedSort();
};

static bool hasCover(QQuickItem* item, const QString& path)
{
    if (!item->isVisible())
        return false;
    if (item->property("source").toUrl().toLocalFile() == path
        && item->property("status").toInt() == 1) // Image.Ready
        return true;
    for (auto* child : item->childItems())
        if (hasCover(child, path))
            return true;
    return false;
}

void UiTests::legacyCoverBackend()
{
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(R"(
        import QtQuick
        Item {
            id: wrapper
            property QtObject api: QtObject {
                property QtObject covers: QtObject {
                    signal changed()
                    signal failed(var game, string reason)
                }
            }
            CoverStore { id: store }
            property string shown: store.urlFor({id: "one"}) || "original"
            property bool editable: store.canEdit({id: "one"})
        }
    )", QUrl::fromLocalFile(QStringLiteral(RETRO_TEST_QML_DIR "/ui/LegacyTest.qml")));
    QScopedPointer<QObject> wrapper(component.create());
    QVERIFY2(wrapper, qPrintable(component.errorString()));
    QCOMPARE(wrapper->property("shown").toString(), QString("original"));
    QVERIFY(!wrapper->property("editable").toBool());
}

static QQuickItem* visibleText(QQuickItem* item, const QString& text)
{
    if (!item->isVisible())
        return nullptr;
    if (item->property("text").toString() == text)
        return item;
    for (auto* child : item->childItems()) {
        if (auto* match = visibleText(child, text))
            return match;
    }
    return nullptr;
}

void UiTests::shelfNavigation()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray exportData = R"json({
        "collections": [{"shortname": "demo", "name": "Demo console", "count": 2}],
        "games": [
            {"id": "first", "title": "Paper Comet", "collection": "demo", "assets":{"boxFront":"art #1.png"}},
            {"id": "second", "title": "Moss Circuit", "collection": "demo"}
        ]
    })json";
    const QByteArray catalogueData = R"json({
        "franchises": {
            "Comet series": [
                {"id": "owned", "name": "Paper Comet", "console": "demo", "kind": "game"},
                {"id": "missing", "name": "Paper Comet II", "console": "demo", "kind": "game"}
            ]
        }
    })json";
    const QString library = dir.filePath("library.json");
    const auto write = [](const QString& path, const QByteArray& data) {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
    };
    QVERIFY(write(library, exportData));
    QVERIFY(write(dir.filePath("catalogue.json"), catalogueData));

    const QString cover = dir.filePath("art #1.png");
    QImage art(40, 40, QImage::Format_RGB32);
    art.fill(Qt::blue);
    QVERIFY(art.save(cover));
    Api api(library, dir.filePath("config"), {}, false);
    registerRetroTypes();
    QStringList errors;
    QQmlApplicationEngine engine;
    connect(&engine, &QQmlEngine::warnings, this, [&errors](const QList<QQmlError>& warnings) {
        for (const QQmlError& warning : warnings)
            errors.append(warning.toString());
    });
    engine.rootContext()->setContextProperty("api", &api);
    engine.rootContext()->setContextProperty("screenshotPath", QString());
    engine.load(QUrl::fromLocalFile(QStringLiteral(RETRO_TEST_QML_DIR "/Main.qml")));
    QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(errors.join('\n')));
    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    QVERIFY(window);
    window->resize(960, 540);
    QVERIFY(QTest::qWaitForWindowActive(window));
    auto* shell = window->contentItem()->childItems().value(0);
    QVERIFY(shell);
    QVERIFY(shell->property("onHome").toBool());
    QTRY_VERIFY(hasCover(shell, cover));
    auto* store = api.findChild<Covers*>();
    auto* game = api.library()->byId("first");
    QVERIFY(store && game);
    const QString overridePath = store->apply(game, QUrl::fromLocalFile(cover));
    QVERIFY(!overridePath.isEmpty());
    QTRY_VERIFY(hasCover(shell, overridePath));
    QVERIFY(store->reset(game));
    QTRY_VERIFY(hasCover(shell, cover));

    // Home must never toggle the hidden grid's current game.
    QTest::keyClick(window, Qt::Key_F);
    QVERIFY(!api.library()->byId("first")->favorite());
    QVERIFY(!api.library()->byId("second")->favorite());

    QTest::keyClick(window, Qt::Key_Down);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(shell->property("page").toString(), QString("collections"));
    // The catalogue above has no built date, so the subtitle must not
    // end with a dangling "catalogue built".
    QTRY_VERIFY(visibleText(shell, "1 series  ·  1 of 2 collected"));

    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(shell->property("page").toString(), QString("franchise"));
    // Its entries have no years either, so there is no "since 0".
    QTRY_VERIFY(visibleText(shell, "1 of 2 collected  ·  1 missing"));
    api.refreshLibrary();
    QTRY_VERIFY(!api.refreshing());
    QCOMPARE(shell->property("page").toString(), QString("franchise"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_COMPARE(shell->property("page").toString(), QString("collections"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(shell->property("page").toString().isEmpty());

    QTest::keyClick(window, Qt::Key_Right);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(shell->property("page").toString(), QString("missing"));
    auto* catalogue = api.findChild<Catalogue*>();
    QVERIFY(catalogue);
    QCOMPARE(catalogue->totalMissing(), 1);
    QTest::keyClick(window, Qt::Key_F);
    QTRY_COMPARE(catalogue->totalWishlisted(), 1);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(shell->property("page").toString().isEmpty());
    api.refreshLibrary();
    QTRY_VERIFY(!api.refreshing());
    QCOMPARE(catalogue->totalWishlisted(), 1);

    QTest::keyClick(window, Qt::Key_E);
    QTRY_COMPARE(shell->property("collectionKey").toString(), QString("games"));
    QTRY_VERIFY(hasCover(shell, cover));
    QTest::keyClick(window, Qt::Key_F);
    QTRY_VERIFY(api.library()->byId("second")->favorite());
    QTest::keyClick(window, Qt::Key_E);
    QTRY_COMPARE(shell->property("collectionKey").toString(), QString("favourites"));
    api.refreshLibrary();
    QTRY_VERIFY(!api.refreshing());
    QCOMPARE(shell->property("collectionKey").toString(), QString("favourites"));
    QTest::keyClick(window, Qt::Key_F);
    QTRY_VERIFY(!api.library()->byId("second")->favorite());
    QTRY_VERIFY(shell->property("onHome").toBool());
    QTest::keyClick(window, Qt::Key_Left);
    QTest::keyClick(window, Qt::Key_Return);
    QCOMPARE(shell->property("page").toString(), QString("collections"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::keyClick(window, Qt::Key_E);
    QTest::keyClick(window, Qt::Key_Slash);
    for (auto key : {Qt::Key_C, Qt::Key_O, Qt::Key_M})
        QTest::keyClick(window, key);
    GameFilterModel* shown = nullptr;
    for (auto* model : shell->findChildren<GameFilterModel*>()) {
        if (model->search().compare("com", Qt::CaseInsensitive) == 0)
            shown = model;
    }
    QVERIFY(shown);
    QTRY_COMPARE(shown->rowCount(), 1);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_COMPARE(shown->rowCount(), 2);
    QTest::keyClick(window, Qt::Key_Escape);
    QTest::keyClick(window, Qt::Key_T);
    QTRY_VERIFY(shell->property("filtersOpen").toBool());
    QTest::keyClick(window, Qt::Key_Down);
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_F);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!shell->property("filtersOpen").toBool());

    // Focus must return to the shelf after leaving the panel.
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(shell->property("inDetail").toBool());
    api.refreshLibrary();
    QTRY_VERIFY(!api.refreshing());
    QVERIFY(shell->property("inDetail").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!shell->property("inDetail").toBool());

    QVERIFY2(errors.isEmpty(), qPrintable(errors.join('\n')));
}

void UiTests::recentlyAddedSort()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString library = dir.filePath("library.json");
    const QByteArray data = R"json({
        "collections": [
            {"shortname": "demo", "name": "Demo console", "count": 2},
            {"shortname": "other", "name": "Other console", "count": 1}
        ],
        "games": [
            {"id": "older", "title": "Aster", "collection": "demo", "added": 100},
            {"id": "newer", "title": "Zinnia", "collection": "demo", "added": 200},
            {"id": "elsewhere", "title": "Bramble", "collection": "other", "added": 300}
        ]
    })json";
    QFile file(library);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(data), data.size());
    file.close();

    const QString config = dir.filePath("config");
    {
        Api api(library, config, {}, false);
        auto* memory = qobject_cast<Memory*>(api.memoryObject());
        QVERIFY(memory);
        memory->set("collectionKey", "console:demo");
        memory->set("sortMode", "Play time");
        memory->set("sortAscending", false);
    }

    registerRetroTypes();
    for (int run = 0; run < 2; ++run) {
        Api api(library, config, {}, false);
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("api", &api);
        engine.rootContext()->setContextProperty("screenshotPath", QString());
        engine.load(QUrl::fromLocalFile(QStringLiteral(RETRO_TEST_QML_DIR "/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        QVERIFY(window);
        window->resize(960, 540);
        QVERIFY(QTest::qWaitForWindowActive(window));
        auto* shell = window->contentItem()->childItems().value(0);
        QVERIFY(shell);
        QTRY_COMPARE(shell->property("collectionKey").toString(), QString("console:demo"));

        GameFilterModel* gridModel = nullptr;
        for (auto* model : shell->findChildren<GameFilterModel*>()) {
            if (model->collection() == "demo")
                gridModel = model;
        }
        QVERIFY(gridModel);
        QTRY_COMPARE(gridModel->rowCount(), 2);

        if (run == 0) {
            QCOMPARE(gridModel->sortMode(), QString("playTime"));
            QTest::keyClick(window, Qt::Key_S);
        }
        QTRY_COMPARE(gridModel->sortMode(), QString("added"));
        QVERIFY(!gridModel->sortAscending());
        QTRY_VERIFY(visibleText(shell, "Recently added"));
        QCOMPARE(gridModel->get(0)->id(), QString("newer"));
        QCOMPARE(gridModel->get(1)->id(), QString("older"));

        if (run == 1) {
            // Cycle back to Play time, then enter the new mode with the sort button.
            for (int i = 0; i < 5; ++i)
                QTest::keyClick(window, Qt::Key_S);
            QTRY_COMPARE(gridModel->sortMode(), QString("playTime"));
            auto* label = visibleText(shell, "Play time");
            QVERIFY(label);
            const auto center = QPointF(label->width() / 2, label->height() / 2);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                              label->mapToScene(center).toPoint());
            QTRY_COMPARE(gridModel->sortMode(), QString("added"));
            QVERIFY(!gridModel->sortAscending());
        }
    }
}

QTEST_MAIN(UiTests)
#include "ui_tests.moc"

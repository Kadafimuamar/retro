#include "Api.h"
#include "Check.h"
#include "Frontend.h"
#include "Library.h"

#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QNetworkRequest>
#include <QQmlNetworkAccessManagerFactory>
#include <QTextStream>
#include <QTimer>
#include "Gamepad.h"

class CachingNetwork : public QQmlNetworkAccessManagerFactory {
public:
    QNetworkAccessManager* create(QObject* parent) override
    {
        auto* nam = new QNetworkAccessManager(parent);
        nam->setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy);
        auto* cache = new QNetworkDiskCache(nam);
        cache->setCacheDirectory(
            QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
            + QStringLiteral("/covers"));
        cache->setMaximumCacheSize(512LL * 1024 * 1024);
        nam->setCache(cache);
        return nam;
    }
};

static int launchFromCommandLine(QGuiApplication& app, Api& api, const QString& query)
{
    QTextStream err(stderr);
    if (!api.library()->loaded()) {
        err << api.error() << '\n';
        return 1;
    }

    Game* match = api.library()->byId(query);
    if (!match) {
        QList<Game*> matches;
        // A title, or the file name it came from: after title cleaning,
        // "Tetris (USA)" is still the way to name one release exactly.
        for (Game* game : api.library()->games()->games()) {
            const QFileInfo file(game->file());
            if (game->title() == query || file.fileName() == query
                || file.completeBaseName() == query)
                matches.append(game);
        }
        if (matches.isEmpty()) {
            err << "No game with this title or ID: " << query << '\n';
            return 1;
        }
        if (matches.size() > 1) {
            err << "Several games have this title. Launch one by ID or file name:\n";
            for (const Game* game : matches)
                err << "  " << game->id() << "  " << QFileInfo(game->file()).fileName() << '\n';
            return 1;
        }
        match = matches.first();
    }

    QObject::connect(&api, &Api::launchFailed, &app, [&app, &err](const QString& message) {
        err << message << '\n' << Qt::flush;
        app.exit(1);
    });
    QObject::connect(&api, &Api::gameFinished, &app, [&app]() { app.exit(0); });
    QTimer::singleShot(0, match, &Game::launch);
    return app.exec();
}

int main(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("retro"));
    app.setApplicationDisplayName(QStringLiteral("Retro"));
    app.setOrganizationName(QStringLiteral("retro"));
    app.setApplicationVersion(QStringLiteral(RETRO_VERSION));
    // Names the Wayland app_id, which is how the compositor matches the
    // window to retro.desktop — without it the taskbar and the window
    // rules get the executable path and no icon.
    app.setDesktopFileName(QStringLiteral("retro"));
    app.setWindowIcon(QIcon(QStringLiteral(":/retro/desktop/retro.svg")));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Retro — a shelf for your games."));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption libraryOpt(
        { QStringLiteral("l"), QStringLiteral("library") },
        QStringLiteral("Read a Pegasus library export"), QStringLiteral("path"));
    QCommandLineOption configOpt(
        QStringLiteral("config"),
        QStringLiteral("Scan ROM directories defined in this configuration"), QStringLiteral("path"));
    QCommandLineOption allowLegacyOpt(
        QStringLiteral("trust-legacy-launch"),
        QStringLiteral("Allow launch commands from a trusted Pegasus export"));
    QCommandLineOption qmlOpt(
        QStringLiteral("qml"),
        QStringLiteral("Interface directory to load"), QStringLiteral("dir"));
    QCommandLineOption fullscreenOpt(
        QStringLiteral("fullscreen"), QStringLiteral("Start fullscreen"));
    QCommandLineOption windowSizeOpt(
        QStringLiteral("window-size"), QStringLiteral("Set initial window dimensions"),
        QStringLiteral("WIDTHxHEIGHT"));
    // Render one frame to a file and exit — how the interface is checked
    // without taking over a display.
    QCommandLineOption shotOpt(
        QStringLiteral("shot"),
        QStringLiteral("Save a screenshot and quit"), QStringLiteral("path"));
    parser.addOption(libraryOpt);
    parser.addOption(configOpt);
    parser.addOption(allowLegacyOpt);
    parser.addOption(qmlOpt);
    parser.addOption(fullscreenOpt);
    parser.addOption(windowSizeOpt);
    parser.addOption(shotOpt);
    // Launch one game by title and exit — lets the launch path be
    // exercised without a display or a human.
    QCommandLineOption launchOpt(
        QStringLiteral("launch"),
        QStringLiteral("Launch a game by title or ID and quit when it exits"), QStringLiteral("game"));
    parser.addOption(launchOpt);
    // Print what the controller reports instead of acting on it. Which
    // physical button SDL calls "a" differs between pad families, and
    // this is how you find out rather than guess.
    QCommandLineOption padTestOpt(
        QStringLiteral("pad-test"),
        QStringLiteral("Print controller input and quit on Ctrl-C"));
    parser.addOption(padTestOpt);
    QCommandLineOption checkOpt(
        QStringLiteral("check"),
        QStringLiteral("Check the folder configuration, emulators and artwork, then quit"));
    parser.addOption(checkOpt);
    parser.process(app);

    if (parser.isSet(configOpt) && parser.isSet(libraryOpt)) {
        QTextStream(stderr) << "Choose either --config or --library.\n";
        return 2;
    }

    QSize windowSize;
    if (parser.isSet(windowSizeOpt)) {
        const QRegularExpression format(QStringLiteral("\\A([1-9][0-9]{0,4})x([1-9][0-9]{0,4})\\z"));
        const auto match = format.match(parser.value(windowSizeOpt));
        if (!match.hasMatch()) {
            QTextStream(stderr) << "Use WIDTHxHEIGHT with positive integers for --window-size.\n";
            return 2;
        }
        windowSize = QSize(match.captured(1).toInt(), match.captured(2).toInt());
    }

    if (parser.isSet(padTestOpt)) {
        QTextStream out(stdout);
        const QString padPath = QStandardPaths::writableLocation(
            QStandardPaths::AppConfigLocation) + QStringLiteral("/pad.json");
        Gamepad pad(padPath);
        out << "\n  " << (pad.connected()
                          ? "Found: " + pad.name()
                          : QStringLiteral("No controller found."))
            << "\n  Map:   " << padPath
            << "\n\n  Press buttons to see what this pad calls them."
            << "\n  Ctrl-C to stop.\n\n" << Qt::flush;
        pad.setDiagnostic(true);
        QObject::connect(&pad, &Gamepad::observed, [&out](const QString& button,
                                                          const QString& action) {
            out << QStringLiteral("    %1  ->  %2\n")
                       .arg(button, -16)
                       .arg(action.isEmpty() ? QStringLiteral("(unbound)") : action)
                << Qt::flush;
        });
        QObject::connect(&pad, &Gamepad::connectedChanged, [&out, &pad]() {
            out << "\n  " << (pad.connected() ? "Connected: " + pad.name()
                                              : QStringLiteral("Disconnected."))
                << "\n\n" << Qt::flush;
        });
        return app.exec();
    }

    const QString configDir =
        QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    const QString defaultConfig = configDir + QStringLiteral("/library.json");
    const QString defaultExport = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + QStringLiteral("/pegasus-launcher/library.json");
    const bool useExport = parser.isSet(libraryOpt)
        || (!parser.isSet(configOpt) && !QFileInfo::exists(defaultConfig) && QFileInfo(defaultExport).isFile());
    const bool allowLegacyLaunch = parser.isSet(allowLegacyOpt);
    if (allowLegacyLaunch && !parser.isSet(libraryOpt)) {
        QTextStream(stderr) << "--trust-legacy-launch applies to a Pegasus export selected with --library.\n";
        return 2;
    }

    if (parser.isSet(checkOpt)) {
        if (useExport) {
            QTextStream(stderr) << "--check reads a folder configuration. Use it with --config or the default library.json.\n";
            return 2;
        }
        QTextStream out(stdout);
        return checkLibrary(parser.isSet(configOpt) ? parser.value(configOpt) : defaultConfig, out);
    }

    const QString libraryPath = useExport
        ? (parser.isSet(libraryOpt) ? parser.value(libraryOpt) : defaultExport) : QString();
    const QString configPath = useExport
        ? QString() : (parser.isSet(configOpt) ? parser.value(configOpt) : defaultConfig);
    Api api(useExport ? libraryPath : configPath, configDir, configPath, allowLegacyLaunch);
    QObject::connect(&app, &QGuiApplication::aboutToQuit, &api, &Api::saveState);
    if (parser.isSet(launchOpt))
        return launchFromCommandLine(app, api, parser.value(launchOpt));

    registerRetroTypes();

    QQmlApplicationEngine engine;
    static CachingNetwork network;
    engine.setNetworkAccessManagerFactory(&network);
    engine.rootContext()->setContextProperty(QStringLiteral("api"), &api);
    engine.rootContext()->setContextProperty(QStringLiteral("screenshotPath"),
        parser.isSet(shotOpt) ? parser.value(shotOpt) : QString());

    QUrl interface(QStringLiteral("qrc:/retro/qml/Main.qml"));
    if (parser.isSet(qmlOpt)) {
        const QDir qmlDir(parser.value(qmlOpt));
        engine.addImportPath(qmlDir.absolutePath());
        interface = QUrl::fromLocalFile(qmlDir.absoluteFilePath(QStringLiteral("Main.qml")));
    }
    engine.load(interface);

    if (engine.rootObjects().isEmpty()) {
        qCritical("Could not load the interface from %s", qPrintable(interface.toDisplayString()));
        return 1;
    }

    auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    if (window) {
        api.setWindow(window);
        if (windowSize.isValid())
            window->resize(windowSize);
        if (parser.isSet(fullscreenOpt)) {
            // Go fullscreen only once the window has actually been put
            // somewhere.
            //
            // A Wayland client cannot choose its own monitor; the
            // compositor places it, and Hyprland places a new window on
            // the monitor you are looking at. Calling showFullScreen()
            // before the first frame asks Qt which screen this window is
            // on while the answer is still "the primary one", so the app
            // opened on the wrong monitor whenever that was not the one
            // you launched it from. Letting it map first, then going
            // fullscreen, keeps it where the compositor put it.
            QObject::connect(window, &QQuickWindow::frameSwapped, window, [window]() {
                static bool once = false;
                if (once)
                    return;
                once = true;
                window->showFullScreen();
            }, Qt::QueuedConnection);
        }
    }

    return app.exec();
}

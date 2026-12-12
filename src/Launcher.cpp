#include "Launcher.h"
#include "Game.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QStandardPaths>
#include <limits>

QStringList tokenizeCommand(const QString& command)
{
    if (command.contains(QChar::Null))
        return {};

    QStringList result;
    QString current;
    QChar quote;
    bool inArgument = false;

    for (qsizetype i = 0; i < command.size(); ++i) {
        const QChar c = command.at(i);
        if (c == QLatin1Char('\\') && quote != QLatin1Char('\'')) {
            if (i + 1 == command.size())
                return {};
            const QChar next = command.at(i + 1);
            if (quote.isNull() || QStringLiteral("\\\"$`\n").contains(next)) {
                ++i;
                if (next != QLatin1Char('\n')) {
                    current += next;
                    inArgument = true;
                }
                continue;
            }
        }
        if (!quote.isNull()) {
            if (c == quote)
                quote = QChar();
            else
                current += c;
        } else if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
            quote = c;
            inArgument = true;
        } else if (c.isSpace()) {
            if (inArgument) {
                result.append(current);
                current.clear();
                inArgument = false;
            }
        } else {
            current += c;
            inArgument = true;
        }
    }

    if (!quote.isNull())
        return {};
    if (inArgument)
        result.append(current);
    return result;
}

namespace {

QString substituteFileArguments(const QString& argument, const QFileInfo& file)
{
    static const QRegularExpression placeholder(QStringLiteral("\\{file\\.(path|name|basename|dir)\\}"));
    const QHash<QString, QString> replacements{
        { QStringLiteral("path"), file.absoluteFilePath() },
        { QStringLiteral("name"), file.fileName() },
        { QStringLiteral("basename"), file.completeBaseName() },
        { QStringLiteral("dir"), file.absolutePath() }
    };
    QString result;
    qsizetype end = 0;
    auto matches = placeholder.globalMatch(argument);
    while (matches.hasNext()) {
        const QRegularExpressionMatch match = matches.next();
        result += argument.mid(end, match.capturedStart() - end);
        result += replacements.value(match.captured(1));
        end = match.capturedEnd();
    }
    return result + argument.mid(end);
}

QString findProgram(const QString& name)
{
    if (QDir::isAbsolutePath(name)) {
        const QFileInfo file(name);
        return file.isFile() && file.isExecutable() ? file.absoluteFilePath() : QString();
    }
    if (name.contains(QLatin1Char('/')))
        return {};

    // Ignore empty and relative PATH entries. A launch should never pick up
    // an executable from the checkout or ROM directory by accident.
    QStringList directories;
    const QStringList path = qEnvironmentVariable("PATH").split(QDir::listSeparator());
    for (const QString& directory : path) {
        if (QDir::isAbsolutePath(directory))
            directories.append(directory);
    }
    if (directories.isEmpty())
        return {};
    return QStandardPaths::findExecutable(name, directories);
}

} // namespace

QString resolveProgram(const QString& name)
{
    return findProgram(name);
}

Launcher::Launcher(QObject* parent) : QObject(parent) {}

void Launcher::setWindow(QQuickWindow* window)
{
    m_window = window;
}

void Launcher::launch(Game* game)
{
    if (!game || m_process)
        return;

    const auto fail = [this, game](const QString& message) {
        emit errorOccurred(message, game);
    };
    if (!game->playable()) {
        fail(game->blocked().isEmpty() ? QStringLiteral("No launch command for this game.")
                                      : game->blocked());
        return;
    }

    const QFileInfo file(game->file());
    if (!file.isFile() || !file.isReadable()) {
        fail(QStringLiteral("The ROM file is missing or unreadable: %1").arg(game->file()));
        return;
    }

    QStringList arguments = game->launchCommand();
    const QString name = arguments.takeFirst();
    const QString program = findProgram(name);
    if (program.isEmpty()) {
        fail(QStringLiteral("Cannot find executable %1. Check the emulator path or PATH.").arg(name));
        return;
    }
    for (QString& argument : arguments)
        argument = substituteFileArguments(argument, file);

    m_game = game;
    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::ForwardedChannels);
    m_process->setWorkingDirectory(file.absolutePath());

    connect(m_process, &QProcess::started, this, [this]() {
        m_clock.start();
        if (m_window) {
            m_previousVisibility = m_window->visibility();
            m_window->hide();
        }
    });
    connect(m_process, &QProcess::errorOccurred, this, [this, name](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        const QString message = QStringLiteral("Could not start %1: %2").arg(name, m_process->errorString());
        const QPointer<Game> game = m_game;
        cleanUp();
        emit errorOccurred(message, game);
    });
    connect(m_process, &QProcess::finished, this, [this, name](int code, QProcess::ExitStatus status) {
        const QPointer<Game> game = m_game;
        if (status == QProcess::CrashExit || code != 0) {
            const QString message = status == QProcess::CrashExit
                ? QStringLiteral("%1 stopped unexpectedly.").arg(name)
                : QStringLiteral("%1 exited with status %2.").arg(name).arg(code);
            cleanUp();
            emit errorOccurred(message, game);
            return;
        }
        const int seconds = static_cast<int>(qMin<qint64>(m_clock.elapsed() / 1000,
                                                        std::numeric_limits<int>::max()));
        if (game)
            game->recordSession(seconds);
        cleanUp();
        emit finished(game, seconds);
    });

    emit runningChanged();
    m_process->start(program, arguments);
}

void Launcher::cleanUp()
{
    m_process->deleteLater();
    m_process = nullptr;
    m_game.clear();
    if (m_window && m_previousVisibility != QWindow::Hidden) {
        m_window->setVisibility(m_previousVisibility);
        m_window->raise();
        m_window->requestActivate();
    }
    m_previousVisibility = QWindow::Hidden;
    emit runningChanged();
}

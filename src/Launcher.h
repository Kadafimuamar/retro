#pragma once
#include <QObject>
#include <QProcess>
#include <QPointer>
#include <QElapsedTimer>
#include <QStringList>
#include <QWindow>

class Game;
class QQuickWindow;

// Runs a game, and gets the window out of the way while it does.
class Launcher : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)

public:
    explicit Launcher(QObject* parent = nullptr);

    bool running() const { return m_process != nullptr; }
    void setWindow(QQuickWindow* window);

public slots:
    void launch(Game* game);

signals:
    void runningChanged();
    void errorOccurred(const QString& message, Game* game);
    void finished(Game* game, int seconds);

private:
    void cleanUp();

    QProcess* m_process = nullptr;
    QPointer<QQuickWindow> m_window;
    QPointer<Game> m_game;
    QElapsedTimer m_clock;
    QWindow::Visibility m_previousVisibility = QWindow::Hidden;
};

// Split a legacy command into arguments. Shell expansion and control
// operators are never evaluated by Retro.
QStringList tokenizeCommand(const QString& cmd);

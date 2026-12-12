#pragma once
#include <QObject>
#include <QElapsedTimer>
#include <QHash>
#include <QPointer>
#include <QString>

class QTimer;
class QWindow;

// A controller, as keystrokes.
//
// The interface already decides everything through key predicates
// (api.keys.isAccept and friends), so the cheapest correct way to add a
// pad is to put one behind them: every button becomes a Qt key event
// posted at the window, and the grid, the game page, the filter panel
// and the cover picker all work without knowing a pad exists. Nothing
// in QML changed to support this.
//
// SDL does the hard part. It carries a mapping database that already
// knows a Switch Pro controller, so this never sees a raw HID report —
// it asks for "the button labelled A" and SDL works out which byte that
// is on this particular pad. It also handles hotplug, so the controller
// can be unplugged mid-session and plugged back in.
//
// WHICH BUTTON IS ACCEPT. Nintendo and Xbox disagree about where A is:
// on a Switch Pro the button labelled A sits where Xbox puts B. SDL can
// report either the label or the position depending on a hint, and
// getting it backwards makes every menu feel wrong. Rather than pick
// and hope, the whole map is data — see pad.json below — and
// `retro --pad-test` prints what SDL actually reports for each press so
// the answer can be looked up rather than guessed at.
class Gamepad : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    Q_PROPERTY(QString name READ name NOTIFY connectedChanged)

public:
    explicit Gamepad(const QString& configPath, QObject* parent = nullptr);
    ~Gamepad() override;

    bool connected() const { return m_pad != nullptr; }
    QString name() const { return m_name; }

    // Where the synthetic key events go.
    void setWindow(QWindow* window);

    // Paused while a game is running: the pad belongs to the emulator
    // then, and arrow keys landing in a hidden launcher would move a
    // selection nobody can see.
    void setActive(bool active);

    // Print every press instead of acting on it, so the map can be
    // checked against the pad in your hands.
    void setDiagnostic(bool on) { m_diagnostic = on; }

signals:
    void connectedChanged();
    void observed(const QString& button, const QString& action);

private:
    void pump();
    bool openPad(int deviceIndex);
    void openAvailablePad();
    void closePad();
    void loadMap(const QString& path);
    void press(int qtKey);
    void hold(const QString& input, int qtKey, bool down);
    void repeatHeld();
    static bool repeats(int qtKey);
    static bool isDirection(int qtKey);

    void* m_pad = nullptr;            // SDL_GameController*
    int m_instance = -1;
    QString m_name;
    QPointer<QWindow> m_window;
    QTimer* m_timer = nullptr;
    bool m_active = true;
    bool m_diagnostic = false;
    bool m_ready = false;

    // SDL button/axis name -> Qt key.
    QHash<QString, int> m_map;

    // What is being held down and when each one next fires.
    //
    // A tap is one press and nothing else; holding starts repeating
    // after a pause and speeds up the longer you hold, which is the
    // difference between stepping through twenty-seven consoles and
    // pressing R twenty-seven times.
    //
    // Several at once, because L/R and the d-pad are different hands.
    // Directions are the exception: they replace each other, since a
    // diagonal on a grid is two separate moves and firing both reads
    // as a jump.
    struct Hold {
        QString input;
        qint64 nextAt = 0;   // ms on m_clock
        int fired = 0;       // repeats so far, which is what accelerates
    };
    QHash<int, Hold> m_holds;
    QElapsedTimer m_clock;

    // Which way each stick axis is currently pushed, so crossing the
    // dead zone fires once rather than on every frame beyond it.
    QHash<int, int> m_axisDir;
};

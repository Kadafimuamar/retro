#include "Gamepad.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QSaveFile>
#include <QTimer>
#include <QWindow>
#include <QtGlobal>

#include <SDL2/SDL.h>

namespace {

// How long a button is held before it starts repeating, and how fast
// it goes after that.
//
// Two speeds, because the two things being repeated are not the same
// size. Moving the cursor one tile is cheap, so it can go quickly.
// Changing console throws away the shelf and builds another one, and
// at tile speed you would overshoot the console you wanted every time.
//
// Both accelerate: the rate drops by `step` on each repeat until it
// hits the floor, so a long hold crosses a hundred covers without the
// first few presses being unusably twitchy.
struct Cadence {
    qint64 delay;   // before the first repeat
    qint64 start;   // interval at the start
    qint64 floor_;  // fastest it will go
    qint64 step;    // knocked off each repeat
};

// The floor is not a taste decision: the grid animates its cursor to
// the new cell over T.anim.fast, and repeating faster than that
// restarts the animation before it lands, so the highlight trails
// behind where you actually are and keeps moving after you let go.
// These two numbers have to agree — see highlightMoveDuration in
// GameGrid.qml.
constexpr Cadence kMove   { 380, 150, 90, 10 };
constexpr Cadence kShelf  { 420, 260, 120, 18 };

const Cadence& cadenceFor(int qtKey)
{
    switch (qtKey) {
    case Qt::Key_Up:
    case Qt::Key_Down:
    case Qt::Key_Left:
    case Qt::Key_Right:
        return kMove;
    default:
        return kShelf;      // consoles, pages: a whole view each time
    }
}

// A stick is pushed when it passes this, and released only when it
// comes back inside the smaller value — so resting near the edge does
// not chatter.
constexpr int kAxisPress  = 18000;   // of 32767
constexpr int kAxisRelease = 11000;

// Triggers are 0..32767 and rest at 0.
constexpr int kTriggerPress = 16000;

const char* buttonName(int button)
{
    switch (button) {
    case SDL_CONTROLLER_BUTTON_A:             return "a";
    case SDL_CONTROLLER_BUTTON_B:             return "b";
    case SDL_CONTROLLER_BUTTON_X:             return "x";
    case SDL_CONTROLLER_BUTTON_Y:             return "y";
    case SDL_CONTROLLER_BUTTON_BACK:          return "back";
    case SDL_CONTROLLER_BUTTON_GUIDE:         return "guide";
    case SDL_CONTROLLER_BUTTON_START:         return "start";
    case SDL_CONTROLLER_BUTTON_LEFTSTICK:     return "leftstick";
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK:    return "rightstick";
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:  return "leftshoulder";
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return "rightshoulder";
    case SDL_CONTROLLER_BUTTON_DPAD_UP:       return "dpup";
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:     return "dpdown";
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:     return "dpleft";
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:    return "dpright";
    default:                                  return "";
    }
}

// Qt key names accepted in pad.json, so the file reads as intent
// rather than as a column of integers.
//
// One table, read both ways. Writing the defaults out through
// QKeySequence instead produced "PgUp", which this does not accept —
// so the file this generated could not be read back by the code that
// generated it.
const QHash<QString, int>& keyNames()
{
    static const QHash<QString, int> names = {
        { QStringLiteral("up"), Qt::Key_Up },
        { QStringLiteral("down"), Qt::Key_Down },
        { QStringLiteral("left"), Qt::Key_Left },
        { QStringLiteral("right"), Qt::Key_Right },
        { QStringLiteral("return"), Qt::Key_Return },
        { QStringLiteral("escape"), Qt::Key_Escape },
        { QStringLiteral("backspace"), Qt::Key_Backspace },
        { QStringLiteral("pageup"), Qt::Key_PageUp },
        { QStringLiteral("pagedown"), Qt::Key_PageDown },
        { QStringLiteral("home"), Qt::Key_Home },
        { QStringLiteral("end"), Qt::Key_End },
        { QStringLiteral("space"), Qt::Key_Space },
        { QStringLiteral("slash"), Qt::Key_Slash },
        { QStringLiteral("tab"), Qt::Key_Tab },
    };
    return names;
}

int keyFromName(const QString& name)
{
    // What someone would plausibly type, beyond the canonical names
    // this writes out itself.
    static const QHash<QString, QString> aliases = {
        { QStringLiteral("esc"), QStringLiteral("escape") },
        { QStringLiteral("enter"), QStringLiteral("return") },
        { QStringLiteral("pgup"), QStringLiteral("pageup") },
        { QStringLiteral("pgdn"), QStringLiteral("pagedown") },
        { QStringLiteral("pgdown"), QStringLiteral("pagedown") },
    };
    QString k = name.trimmed().toLower();
    k = aliases.value(k, k);
    if (keyNames().contains(k))
        return keyNames().value(k);
    if (k.size() == 1 && k.at(0).isLetterOrNumber())
        return k.at(0).toUpper().unicode();
    return 0;
}

QString nameForKey(int key)
{
    for (auto it = keyNames().cbegin(); it != keyNames().cend(); ++it)
        if (it.value() == key)
            return it.key();
    if (key >= 0x20 && key < 0x7f)
        return QString(QChar(key)).toLower();
    return QString::number(key);
}

} // namespace


Gamepad::Gamepad(const QString& configPath, QObject* parent)
    : QObject(parent)
{
    // The defaults. Movement is the obvious part; the rest follows the
    // keys the interface already advertises along the bottom of the
    // screen, so what a button does can be read off the dock.
    //
    // `a` and `b` are whatever SDL calls them — see the note in the
    // header. Swap them in pad.json if they come out crossed.
    m_map = {
        { QStringLiteral("dpup"), Qt::Key_Up },
        { QStringLiteral("dpdown"), Qt::Key_Down },
        { QStringLiteral("dpleft"), Qt::Key_Left },
        { QStringLiteral("dpright"), Qt::Key_Right },
        { QStringLiteral("a"), Qt::Key_Return },        // open, then play
        { QStringLiteral("b"), Qt::Key_Escape },        // back
        { QStringLiteral("x"), Qt::Key_F },             // favourite
        { QStringLiteral("y"), Qt::Key_T },             // filters
        { QStringLiteral("start"), Qt::Key_Return },
        { QStringLiteral("back"), Qt::Key_Escape },
        { QStringLiteral("guide"), Qt::Key_Escape },
        { QStringLiteral("leftshoulder"), Qt::Key_Q },  // previous console
        { QStringLiteral("rightshoulder"), Qt::Key_E }, // next console
        { QStringLiteral("lefttrigger"), Qt::Key_PageUp },
        { QStringLiteral("righttrigger"), Qt::Key_PageDown },
        { QStringLiteral("leftstick"), Qt::Key_S },     // sort
        { QStringLiteral("rightstick"), Qt::Key_H },    // hide empty consoles
        // The left stick doubles the d-pad; the right one pages.
        { QStringLiteral("leftx-"), Qt::Key_Left },
        { QStringLiteral("leftx+"), Qt::Key_Right },
        { QStringLiteral("lefty-"), Qt::Key_Up },
        { QStringLiteral("lefty+"), Qt::Key_Down },
        { QStringLiteral("righty-"), Qt::Key_PageUp },
        { QStringLiteral("righty+"), Qt::Key_PageDown },
    };
    loadMap(configPath);

    // No window of SDL's own, so without this it would only see the pad
    // while something it owns has focus — which is never.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    // SDL installs handlers for SIGINT and SIGTERM and turns them into
    // an SDL_QUIT event. Nothing here reads SDL's event queue for that,
    // so the process became unkillable by anything short of SIGKILL —
    // Ctrl-C in --pad-test included, which is the one thing that mode
    // tells you to press. This is a library inside an application that
    // already has its own idea of how it exits.
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    // Nothing here draws, makes a sound or opens a window.
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
        qWarning("gamepad: SDL would not start: %s", SDL_GetError());
        return;
    }
    m_ready = true;

    openAvailablePad();

    m_clock.start();

    m_timer = new QTimer(this);
    m_timer->setInterval(16);              // a frame
    connect(m_timer, &QTimer::timeout, this, &Gamepad::pump);
    m_timer->start();
}

Gamepad::~Gamepad()
{
    closePad();
    if (m_ready)
        SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
}

void Gamepad::loadMap(const QString& path)
{
    const QFileInfo info(path);
    if ((info.exists() || info.isSymLink()) && !info.isFile()) {
        qWarning("gamepad: button map must be a regular file");
        return;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (QFileInfo::exists(path) || QFileInfo(path).isSymLink()) {
            qWarning("gamepad: cannot read the button map: %s", qPrintable(f.errorString()));
            return;
        }
        // Write the defaults out once, so there is something to edit
        // rather than a format to guess at.
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSaveFile out(path);
        QJsonObject options;
        for (auto it = m_map.cbegin(); it != m_map.cend(); ++it)
            options.insert(it.key(), nameForKey(it.value()));
        const auto data = QJsonDocument(options).toJson(QJsonDocument::Indented);
        if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.commit())
            qWarning("gamepad: could not write %s: %s",
                     qPrintable(path), qPrintable(out.errorString()));
        return;
    }
    constexpr qint64 limit = 64 * 1024;
    const auto data = f.read(limit + 1);
    const auto doc = data.size() <= limit ? QJsonDocument::fromJson(data) : QJsonDocument();
    if (!doc.isObject()) {
        qWarning("gamepad: invalid button map; using defaults");
        return;
    }
    const QJsonObject o = doc.object();
    for (const QString& button : o.keys()) {
        const auto value = o.value(button);
        if (!value.isString())
            continue;
        const int key = keyFromName(value.toString());
        if (key)
            m_map.insert(button, key);
        else if (value.toString().isEmpty())
            m_map.remove(button);
        else
            qWarning("gamepad: ignoring unknown key name for %s", qPrintable(button));
    }
}

void Gamepad::setWindow(QWindow* window)
{
    if (m_window)
        disconnect(m_window, nullptr, this, nullptr);
    m_holds.clear();
    m_window = window;
    if (window) {
        connect(window, &QWindow::activeChanged, this, [this]() {
            m_holds.clear();
        });
    }
}

void Gamepad::setActive(bool active)
{
    if (m_active == active)
        return;
    m_active = active;
    // Let go of whatever was held, or the repeat would keep firing into
    // a window that is no longer listening.
    m_holds.clear();
}

bool Gamepad::openPad(int deviceIndex)
{
    if (!SDL_IsGameController(deviceIndex))
        return false;
    SDL_GameController* c = SDL_GameControllerOpen(deviceIndex);
    if (!c)
        return false;
    m_pad = c;
    SDL_Joystick* joystick = SDL_GameControllerGetJoystick(c);
    m_instance = SDL_JoystickInstanceID(joystick);
    const char* n = SDL_JoystickName(joystick);
    if (!n)
        n = SDL_GameControllerName(c);
    m_name = n ? QString::fromUtf8(n) : QStringLiteral("Controller");
    emit connectedChanged();
    return true;
}

void Gamepad::openAvailablePad()
{
    for (int i = 0; i < SDL_NumJoysticks(); ++i)
        if (openPad(i))
            return;
}

void Gamepad::closePad()
{
    if (!m_pad)
        return;
    SDL_GameControllerClose(static_cast<SDL_GameController*>(m_pad));
    m_pad = nullptr;
    m_instance = -1;
    m_name.clear();
    m_holds.clear();
    m_axisDir.clear();
    emit connectedChanged();
}

void Gamepad::press(int qtKey)
{
    if (!m_window || !qtKey)
        return;
    // A press and a release, because the interface checks
    // isAutoRepeat and some handlers only act on one of the two.
    QKeyEvent down(QEvent::KeyPress, qtKey, Qt::NoModifier);
    QKeyEvent up(QEvent::KeyRelease, qtKey, Qt::NoModifier);
    QCoreApplication::sendEvent(m_window, &down);
    QCoreApplication::sendEvent(m_window, &up);
}

bool Gamepad::isDirection(int qtKey)
{
    return qtKey == Qt::Key_Up || qtKey == Qt::Key_Down
        || qtKey == Qt::Key_Left || qtKey == Qt::Key_Right;
}

// What is worth repeating: moving about, and paging through. Not
// favourite, not filters, not accept or back — holding those should
// do exactly what tapping them does, once.
bool Gamepad::repeats(int qtKey)
{
    if (isDirection(qtKey))
        return true;
    switch (qtKey) {
    case Qt::Key_PageUp:
    case Qt::Key_PageDown:
    case Qt::Key_Q:          // previous console
    case Qt::Key_E:          // next console
        return true;
    default:
        return false;
    }
}

void Gamepad::hold(const QString& input, int qtKey, bool down)
{
    if (!down) {
        if (m_holds.value(qtKey).input == input)
            m_holds.remove(qtKey);
        return;
    }

    // A tap is this press and nothing more; the repeat only starts if
    // the button is still down when the delay runs out.
    press(qtKey);
    if (!repeats(qtKey))
        return;

    if (isDirection(qtKey)) {
        // One direction at a time.
        for (const int k : m_holds.keys())
            if (isDirection(k))
                m_holds.remove(k);
    }
    m_holds.insert(qtKey, { input, m_clock.elapsed() + cadenceFor(qtKey).delay, 0 });
}

void Gamepad::repeatHeld()
{
    if (m_holds.isEmpty())
        return;
    const qint64 now = m_clock.elapsed();

    // Which ones are due is decided before any of them is pressed.
    // press() delivers the event synchronously and QML runs off the
    // back of it, so holding an iterator across that would be trusting
    // a handler never to touch this map.
    QList<int> due;
    for (auto it = m_holds.cbegin(); it != m_holds.cend(); ++it)
        if (now >= it->nextAt)
            due.append(it.key());

    for (const int key : due) {
        auto it = m_holds.find(key);
        if (it == m_holds.end())
            continue;                 // released while we were working
        const Cadence& c = cadenceFor(key);
        it->fired++;
        it->nextAt = now + qMax(c.floor_, c.start - c.step * it->fired);
        press(key);
    }
}

void Gamepad::pump()
{
    if (!m_ready)
        return;

    SDL_PumpEvents();
    // Check the opened handle before dispatching any queued input
    // from a controller that has already been unplugged.
    if (m_pad && !SDL_GameControllerGetAttached(static_cast<SDL_GameController*>(m_pad))) {
        closePad();
        openAvailablePad();
    }

    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_CONTROLLERDEVICEADDED:
            if (!m_pad)
                openPad(e.cdevice.which);
            break;

        case SDL_CONTROLLERDEVICEREMOVED:
            if (e.cdevice.which == m_instance) {
                closePad();
                openAvailablePad();
            }
            break;

        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP: {
            if (e.cbutton.which != m_instance)
                break;
            const QString name = QString::fromLatin1(buttonName(e.cbutton.button));
            if (name.isEmpty())
                break;
            const bool down = (e.type == SDL_CONTROLLERBUTTONDOWN);
            const int key = m_map.value(name, 0);

            if (m_diagnostic) {
                if (down)
                    emit observed(name, key ? nameForKey(key) : QString());
                break;
            }
            if (!m_active || !m_window || !m_window->isActive() || !key)
                break;

            // hold() presses on the way down and starts the repeat
            // only for the things worth repeating; everything else
            // fires once however long it is held.
            if (down || repeats(key))
                hold(name, key, down);
            break;
        }

        case SDL_CONTROLLERAXISMOTION: {
            if (e.caxis.which != m_instance)
                break;
            const int axis = e.caxis.axis;
            const int value = e.caxis.value;

            QString base;
            bool isTrigger = false;
            switch (axis) {
            case SDL_CONTROLLER_AXIS_LEFTX:  base = QStringLiteral("leftx"); break;
            case SDL_CONTROLLER_AXIS_LEFTY:  base = QStringLiteral("lefty"); break;
            case SDL_CONTROLLER_AXIS_RIGHTX: base = QStringLiteral("rightx"); break;
            case SDL_CONTROLLER_AXIS_RIGHTY: base = QStringLiteral("righty"); break;
            case SDL_CONTROLLER_AXIS_TRIGGERLEFT:
                base = QStringLiteral("lefttrigger"); isTrigger = true; break;
            case SDL_CONTROLLER_AXIS_TRIGGERRIGHT:
                base = QStringLiteral("righttrigger"); isTrigger = true; break;
            default: break;
            }
            if (base.isEmpty())
                break;

            const int was = m_axisDir.value(axis, 0);
            int now = was;
            if (isTrigger) {
                now = value > (was == 0 ? kTriggerPress : kAxisRelease) ? 1 : 0;
            } else if (value > kAxisPress) {
                now = 1;
            } else if (value < -kAxisPress) {
                now = -1;
            } else if (qAbs(value) < kAxisRelease || value * was < 0) {
                now = 0;
            }
            if (now == was)
                break;
            m_axisDir.insert(axis, now);

            const QString name = isTrigger ? base
                               : base + (now > 0 ? QStringLiteral("+")
                                                 : QStringLiteral("-"));
            const QString held = isTrigger ? base
                               : base + (was > 0 ? QStringLiteral("+")
                                                 : QStringLiteral("-"));

            if (m_diagnostic) {
                if (now != 0) {
                    const int k = m_map.value(name, 0);
                    emit observed(name, k ? nameForKey(k) : QString());
                }
                break;
            }
            if (!m_active || !m_window || !m_window->isActive())
                break;

            if (was != 0) {
                const int key = m_map.value(held, 0);
                if (key)
                    hold(held, key, false);
            }
            if (now != 0) {
                const int key = m_map.value(name, 0);
                if (key)
                    hold(name, key, true);
            }
            break;
        }

        default:
            break;
        }
    }

    if (m_active && !m_diagnostic && m_window && m_window->isActive())
        repeatHeld();
}

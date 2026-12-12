#include "Gamepad.h"

#include <QFile>
#include <QKeyEvent>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QWindow>

#include <SDL.h>

class InputWindow : public QWindow {
public:
    QList<int> presses;

protected:
    void keyPressEvent(QKeyEvent* event) override { presses.append(event->key()); }
};

class GamepadTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        QVERIFY2(SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0, SDL_GetError());
        if (SDL_NumJoysticks() > 0)
            QSKIP("Disconnect physical controllers to run isolated virtual-controller tests");
    }

    void cleanupTestCase() { SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER); }

    void cleanup()
    {
        for (int i = SDL_NumJoysticks() - 1; i >= 0; --i)
            if (SDL_JoystickIsVirtual(i))
                SDL_JoystickDetachVirtual(i);
    }

    void mapAndHotplug()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString map = dir.filePath("pad.json");
        QFile file(map);
        QVERIFY(file.open(QIODevice::WriteOnly));
        const QByteArray mapping = R"({"a":"esc","b":42,"x":"","y":"invalid","leftx+":"pgdn"})";
        QCOMPARE(file.write(mapping), mapping.size());
        file.close();

        QTest::ignoreMessage(QtWarningMsg, "gamepad: ignoring unknown key name for y");
        Gamepad pad(map);
        pad.setDiagnostic(true);
        QSignalSpy events(&pad, &Gamepad::observed);
        QVERIFY(!pad.connected());

        const int first = attach("Retro test controller 1");
        const int second = attach("Retro test controller 2");
        QVERIFY2(first >= 0 && second >= 0, SDL_GetError());
        QTRY_COMPARE(pad.name(), QString("Retro test controller 1"));

        sendButton(second, SDL_CONTROLLER_BUTTON_A);
        sendButton(first, SDL_CONTROLLER_BUTTON_A);
        sendButton(first, SDL_CONTROLLER_BUTTON_B);
        sendButton(first, SDL_CONTROLLER_BUTTON_X);
        sendButton(first, SDL_CONTROLLER_BUTTON_Y);
        sendAxis(first, SDL_CONTROLLER_AXIS_LEFTX, 26000);
        sendAxis(first, SDL_CONTROLLER_AXIS_LEFTX, -26000);
        QTRY_COMPARE(events.size(), 6);
        QCOMPARE(events[0], QVariantList({"a", "escape"}));
        QCOMPARE(events[1], QVariantList({"b", "escape"}));
        QCOMPARE(events[2], QVariantList({"x", QString()}));
        QCOMPARE(events[3], QVariantList({"y", "t"}));
        QCOMPARE(events[4], QVariantList({"leftx+", "pagedown"}));
        QCOMPARE(events[5], QVariantList({"leftx-", "left"}));

        QCOMPARE(SDL_JoystickDetachVirtual(first), 0);
        QTRY_COMPARE(pad.name(), QString("Retro test controller 2"));
        sendButton(0, SDL_CONTROLLER_BUTTON_A);
        QTRY_COMPARE(events.size(), 7);
        QCOMPARE(events.last(), QVariantList({"a", "escape"}));
        QCOMPARE(SDL_JoystickDetachVirtual(0), 0);
        QTRY_VERIFY(!pad.connected());
    }

    void navigationRepeatAndPause()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        InputWindow window;
        window.show();
        QVERIFY(QTest::qWaitForWindowActive(&window));
        Gamepad pad(dir.filePath("pad.json"));
        pad.setWindow(&window);
        QVERIFY(QFile::exists(dir.filePath("pad.json")));

        const int index = attach("Navigation pad");
        QVERIFY2(index >= 0, SDL_GetError());
        QTRY_VERIFY(pad.connected());

        sendButton(index, SDL_CONTROLLER_BUTTON_A);
        QTRY_COMPARE(window.presses, QList<int>{Qt::Key_Return});
        QTest::qWait(450);
        QCOMPARE(window.presses.size(), 1);

        sendAxis(index, SDL_CONTROLLER_AXIS_LEFTX, 28000);
        QTRY_COMPARE(window.presses.last(), Qt::Key_Right);
        QTRY_VERIFY(window.presses.size() >= 3);

        sendAxis(index, SDL_CONTROLLER_AXIS_LEFTX, -28000);
        QTRY_COMPARE(window.presses.last(), Qt::Key_Left);
        const int reversedSize = window.presses.size();
        QTRY_VERIFY(window.presses.size() > reversedSize);
        QCOMPARE(window.presses.last(), Qt::Key_Left);

        pad.setActive(false);
        const int pausedSize = window.presses.size();
        sendButton(index, SDL_CONTROLLER_BUTTON_A);
        QTest::qWait(450);
        QCOMPARE(window.presses.size(), pausedSize);
        pad.setActive(true);
        sendButton(index, SDL_CONTROLLER_BUTTON_B);
        QTRY_COMPARE(window.presses.size(), pausedSize + 1);
        QCOMPARE(window.presses.last(), Qt::Key_Escape);
    }

private:
    static int attach(const char* name)
    {
        SDL_VirtualJoystickDesc description{};
        description.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        description.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
        description.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
        description.naxes = SDL_CONTROLLER_AXIS_MAX;
        description.name = name;
        return SDL_JoystickAttachVirtualEx(&description);
    }

    static void sendButton(int index, SDL_GameControllerButton button)
    {
        SDL_Event event{};
        event.type = SDL_CONTROLLERBUTTONDOWN;
        event.cbutton.which = SDL_JoystickGetDeviceInstanceID(index);
        event.cbutton.button = button;
        QCOMPARE(SDL_PushEvent(&event), 1);
    }

    static void sendAxis(int index, SDL_GameControllerAxis axis, Sint16 value)
    {
        SDL_Event event{};
        event.type = SDL_CONTROLLERAXISMOTION;
        event.caxis.which = SDL_JoystickGetDeviceInstanceID(index);
        event.caxis.axis = axis;
        event.caxis.value = value;
        QCOMPARE(SDL_PushEvent(&event), 1);
    }
};

QTEST_MAIN(GamepadTests)
#include "gamepad_tests.moc"

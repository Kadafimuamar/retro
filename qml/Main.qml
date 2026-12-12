import QtQuick
import QtQuick.Window
import "js/Theme.js" as T

Window {
    id: win
    width: Math.min(1600, Math.floor(Screen.width * 0.90))
    height: Math.min(900, Math.floor(Screen.height * 0.85))
    visible: true
    title: "Retro"
    color: T.color.ground

    Shell {
        anchors.fill: parent
        focus: true
    }

    // Wait for image loading and the first layout before capturing the window.
    Timer {
        interval: 1200
        running: screenshotPath !== ""
        onTriggered: {
            const pending = win.contentItem.grabToImage(function (result) {
                const saved = result.saveToFile(screenshotPath)
                if (!saved)
                    console.error("Could not save the screenshot")
                Qt.exit(saved ? 0 : 1)
            })
            if (!pending)
                Qt.exit(1)
        }
    }

    Timer {
        interval: 10000
        running: screenshotPath !== ""
        onTriggered: {
            console.error("Timed out capturing the screenshot")
            Qt.exit(1)
        }
    }
}

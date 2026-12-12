import QtQuick
import "../js/Theme.js" as T

// Where you are in something longer than the screen.
//
// Nothing here had one: the grid scrolls through a hundred covers, the
// game page runs past its own fold, and neither said how far down you
// were or how much was left. A shelf you can get lost in is the one
// thing a shelf should not be.
//
// Shown only while it is true. It fades in when the view moves and out
// again a moment later, and never appears at all when everything
// already fits — a permanent bar against a short page is furniture
// that tells you nothing.
//
// Place it as a SIBLING of the view it belongs to:
//
//     GameGrid { id: grid; ... }
//     ScrollHint { flick: grid; scale_: root.scale_ }
Item {
    id: root

    property Flickable flick: null
    property real scale_: 1.0
    property real inset: 3

    property real minThumb: 28

    readonly property real ratio: flick ? flick.visibleArea.heightRatio : 1
    readonly property bool scrollable: flick !== null && ratio < 0.999

    // How far through, 0 to 1. yPosition runs from 0 to (1 - ratio)
    // rather than 0 to 1, because it measures the TOP of the visible
    // area — at the bottom of the page it stops one screenful short.
    readonly property real progress:
        scrollable ? Math.min(1, Math.max(0, flick.visibleArea.yPosition / (1 - ratio))) : 0

    anchors.top: flick ? flick.top : undefined
    anchors.bottom: flick ? flick.bottom : undefined
    anchors.right: flick ? flick.right : undefined
    anchors.topMargin: 2 * scale_
    anchors.bottomMargin: 2 * scale_
    anchors.rightMargin: inset * scale_
    width: 4 * scale_
    visible: scrollable && flick.visible

    // Dragging the bar is not offered, so it must not eat a click meant
    // for whatever is under it.
    enabled: false

    Rectangle {
        id: thumb
        width: parent.width
        radius: width / 2
        color: T.color.textDim

        // Proportional to how much of the content fits, with a floor
        // so a very long view still leaves something to see and aim
        // at. Travelling the leftover track rather than the whole of
        // it is what keeps the floor from pushing the thumb off the
        // bottom edge.
        height: Math.max(root.minThumb * root.scale_, root.height * root.ratio)
        y: (root.height - height) * root.progress

        opacity: 0
        Behavior on opacity {
            NumberAnimation { duration: T.anim.slow }
        }
    }

    // Visible while it is moving, and for long enough afterwards to
    // read where it stopped.
    Timer {
        id: idle
        interval: 900
        onTriggered: thumb.opacity = 0
    }

    function wake() {
        if (!root.scrollable)
            return
        thumb.opacity = 0.55
        idle.restart()
    }

    Connections {
        target: root.flick
        enabled: root.flick !== null
        function onContentYChanged() { root.wake() }
        function onMovingChanged() { root.wake() }
    }
}

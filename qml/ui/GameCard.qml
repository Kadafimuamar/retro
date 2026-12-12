import QtQuick
import "../js/Theme.js" as T

// One squircle tile, shaped to its console's box art. Deliberately
// captionless: the selected game's title appears in the centre pill at
// the top, as in iiSU. The tile is pure artwork, which is what makes the
// grid read as a console home screen rather than a file browser.
Item {
    id: root

    property var game: null
    property real scale_: 1.0
    property bool selected: false
    property var covers: null     // CoverStore, when one is in play

    readonly property bool completed: game ? game.completed === true : false

    signal activated()            // launch now
    signal detailsRequested()     // open the detail page
    signal hoverEntered()

    // Corner radius follows the SHORTER side, so a landscape SNES box and
    // a tall GameCube case get the same visual roundness. A fixed radius
    // would swallow the short edge of a wide tile.
    //
    // The ratio is the one the covers are actually drawn with, so the
    // tile's clip lands on the cover's own corner instead of slicing
    // across it, and everything keyed to this radius — the shadow, the
    // hairline, the selection ring — traces the artwork's real outline.
    readonly property int radius_: Math.round(
        Math.max(4 * scale_,
                 Math.min(T.metric.tileRadius * scale_,
                          Math.min(width, height) * T.metric.artCorner)))

    // Hovered or selected tiles lift and brighten slightly.
    readonly property bool lifted: selected || hover.containsMouse

    scale: lifted ? 1.055 : 1.0
    z: lifted ? 2 : 1
    Behavior on scale {
        NumberAnimation { duration: T.anim.fast; easing.type: Easing.OutQuad }
    }

    // ── drop shadow, so tiles sit above the blurred artwork ──────────
    Rectangle {
        anchors.fill: parent
        anchors.margins: -1
        radius: root.radius_ + 1
        color: T.color.shadow
        opacity: root.lifted ? 0.5 : 0.28
        Behavior on opacity {
            NumberAnimation { duration: T.anim.fast }
        }
    }

    // ── artwork ──────────────────────────────────────────────────────
    Rectangle {
        anchors.fill: parent
        radius: root.radius_
        color: T.color.glass
        clip: true

        Image {
            id: art
            anchors.fill: parent
            source: {
                var mine = root.covers ? root.covers.urlFor(root.game) : ""
                if (mine !== "")
                    return mine
                if (!root.game || !root.game.assets)
                    return ""
                return root.game.assets.boxFront
                    || root.game.assets.tile
                    || root.game.assets.logo
                    || root.game.assets.poster
                    || root.game.assets.screenshot
                    || ""
            }
            // Fit, never crop. The tile is already the right shape for
            // this console, so a correct cover fills it exactly; an odd
            // one letterboxes on the glass rather than losing its edges.
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            cache: true
            smooth: true
            mipmap: true
            sourceSize.width: Math.max(1, Math.round(root.width * 2))
            opacity: status === Image.Ready ? 1 : 0
            Behavior on opacity {
                NumberAnimation { duration: T.anim.normal }
            }
        }

        // Fallback: initials on glass, so a missing cover still reads as
        // a deliberate tile rather than a broken image.
        Column {
            anchors.centerIn: parent
            visible: art.status !== Image.Ready
            spacing: 4 * root.scale_
            width: parent.width - 16 * root.scale_

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: {
                    if (!root.game || !root.game.title)
                        return "?"
                    var w = String(root.game.title)
                        .replace(/[^A-Za-z0-9 ]/g, " ").trim().split(/\s+/)
                    var out = ""
                    for (var i = 0; i < w.length && out.length < 3; i++)
                        if (w[i].length) out += w[i][0].toUpperCase()
                    return out || "?"
                }
                font.family: T.font.ui
                font.pixelSize: T.size.title * root.scale_
                font.weight: Font.DemiBold
                font.letterSpacing: 1.5 * root.scale_
                color: T.color.textDim
            }
        }
    }

    // ── inner hairline, keeps pale covers off the background ─────────
    Rectangle {
        anchors.fill: parent
        radius: root.radius_
        color: "transparent"
        border.width: 1
        border.color: T.color.stroke
    }

    // ── selection ring ───────────────────────────────────────────────
    Rectangle {
        anchors.fill: parent
        anchors.margins: -3 * root.scale_
        radius: root.radius_ + 3 * root.scale_
        color: "transparent"
        border.width: 3 * root.scale_
        border.color: T.color.accent
        opacity: root.selected ? 1 : 0
        Behavior on opacity {
            NumberAnimation { duration: T.anim.fast }
        }
    }

    // ── completed marker ─────────────────────────────────────────────
    // Bottom-right: the top-left corner is where the iiSU covers carry
    // their console badge, so a tick there sat on top of the artwork's
    // own mark. Diagonally opposite the favourite star, so a game can
    // be both without the two colliding.
    Item {
        visible: root.completed
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        anchors.margins: 8 * root.scale_
        width: 25 * root.scale_
        height: width

        // A dark disc under the badge: gold on a pale cover has little
        // to separate it from the art without one.
        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: T.color.groundDeep
            opacity: 0.55
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1.5 * root.scale_
            radius: width / 2
            color: T.color.gold
            Text {
                anchors.centerIn: parent
                text: "✓"
                font.family: T.font.ui
                font.pixelSize: 13 * root.scale_
                font.weight: Font.Bold
                color: T.color.groundDeep
            }
        }
    }

    // A gold edge, so completion reads at a glance across a full grid
    // without having to find a small badge on every tile. Follows the
    // artwork's own corner like everything else keyed to radius_.
    Rectangle {
        anchors.fill: parent
        radius: root.radius_
        color: "transparent"
        border.width: 2.5 * root.scale_
        border.color: T.color.gold
        opacity: root.completed && !root.selected ? 0.9 : 0
        Behavior on opacity { NumberAnimation { duration: T.anim.fast } }
    }

    // ── version marker ───────────────────────────────────────────────
    // Only when another game on this console has the same title: two
    // releases of one game would otherwise be two identical tiles.
    Rectangle {
        visible: root.game ? (root.game.ambiguous === true && root.game.version !== "") : false
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.margins: 7 * root.scale_
        width: Math.min(versionText.implicitWidth + 12 * root.scale_,
                        parent.width - (root.completed ? 44 : 14) * root.scale_)
        height: 20 * root.scale_
        radius: height / 2
        color: T.color.glass
        border.width: 1
        border.color: T.color.stroke
        Text {
            id: versionText
            anchors.fill: parent
            anchors.leftMargin: 6 * root.scale_
            anchors.rightMargin: 6 * root.scale_
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignHCenter
            textFormat: Text.PlainText
            text: root.game ? root.game.version : ""
            font.family: T.font.ui
            font.pixelSize: T.size.micro * root.scale_
            font.weight: Font.DemiBold
            color: T.color.text
            elide: Text.ElideRight
        }
    }

    // ── favourite marker ─────────────────────────────────────────────
    Rectangle {
        visible: root.game && root.game.favorite
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 7 * root.scale_
        width: 22 * root.scale_
        height: width
        radius: width / 2
        color: T.color.glass
        border.width: 1
        border.color: T.color.stroke
        Text {
            anchors.centerIn: parent
            text: "★"
            font.pixelSize: 12 * root.scale_
            color: T.color.gold
        }
    }

    // ── pointer ──────────────────────────────────────────────────────
    MouseArea {
        id: hover
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: Qt.PointingHandCursor

        onEntered: root.hoverEntered()
        // `mouse` is the implicit MouseEvent parameter (Qt 5 idiom).
        onClicked: {
            if (mouse.button === Qt.RightButton)
                root.activated()
            else
                root.detailsRequested()
        }
        onDoubleClicked: root.activated()
    }
}

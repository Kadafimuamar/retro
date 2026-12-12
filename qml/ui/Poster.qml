import QtQuick
import "../js/Theme.js" as T

// Box art with a graceful fallback. Pegasus assets are often missing on a
// freshly scraped library, so an empty cover must still look deliberate:
// the game's initials on a flat surface, not a broken-image icon.
Item {
    id: root

    property var game: null
    property real scale_: 1.0
    property int radius: T.metric.cardRadius * scale_
    property var covers: null         // CoverStore, when one is in play

    // Preferred asset order: a cover set in the launcher this session,
    // then front box art, then whole-box, then logo/tile.
    readonly property string source: {
        var mine = covers ? covers.urlFor(game) : ""
        if (mine !== "")
            return mine
        if (!game || !game.assets)
            return ""
        return game.assets.boxFront
            || game.assets.boxFull
            || game.assets.poster
            || game.assets.tile
            || game.assets.logo
            || ""
    }
    readonly property bool hasArt: source !== "" && art.status === Image.Ready

    // ── fallback plate ───────────────────────────────────────────────
    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: T.color.surfaceUp
        border.width: 1
        border.color: T.color.line
        visible: !root.hasArt

        Column {
            anchors.centerIn: parent
            spacing: 6 * root.scale_
            width: parent.width - 20 * root.scale_

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: {
                    if (!root.game || !root.game.title)
                        return "?"
                    var words = String(root.game.title)
                        .replace(/[^A-Za-z0-9 ]/g, " ").trim().split(/\s+/)
                    var out = ""
                    for (var i = 0; i < words.length && out.length < 3; i++)
                        if (words[i].length)
                            out += words[i][0].toUpperCase()
                    return out || "?"
                }
                font.family: T.font.ui
                font.pixelSize: T.size.title * root.scale_
                font.weight: Font.DemiBold
                font.letterSpacing: 1.5 * root.scale_
                color: T.color.textDim
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: "no artwork"
                font.family: T.font.ui
                font.features: T.tabular
                font.pixelSize: T.size.micro * root.scale_
                color: T.color.textDim
                opacity: 0.65
                elide: Text.ElideRight
            }
        }
    }

    // ── artwork, rounded by clipping ─────────────────────────────────
    // A clipped Rectangle is cheaper per grid cell than an OpacityMask.
    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: "transparent"
        clip: true

        Image {
            id: art
            anchors.fill: parent
            source: root.source
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            cache: true
            smooth: true
            mipmap: true
            // Cap decode size: a 2000px scan need not fully decode for a
            // 180px grid cell.
            sourceSize.width: Math.max(1, Math.round(root.width * 2))
            opacity: root.hasArt ? 1 : 0
            Behavior on opacity {
                NumberAnimation { duration: T.anim.normal; easing.type: Easing.OutQuad }
            }
        }
    }

    // Hairline so pale covers do not bleed into the dark ground.
    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: "transparent"
        border.width: 1
        border.color: Qt.rgba(1, 1, 1, 0.07)
        visible: root.hasArt
    }
}

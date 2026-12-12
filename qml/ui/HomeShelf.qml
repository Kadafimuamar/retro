import QtQuick
import "../js/Theme.js" as T

// A row of games under a heading: continue playing, recently added,
// whatever the home screen wants to put in front of you.
//
// Deliberately different from the grid: a click here LAUNCHES rather
// than opening the game page, because the point of a shelf is getting
// into something in one action. Hover shows the play glyph so that
// difference is stated rather than discovered; right-click opens the
// page, which is the grid's inverse.
//
// Hidden entirely when it has nothing in it, so a new library is not
// topped by a row of empty slots.
Item {
    id: root

    property real scale_: 1.0
    property var model: null
    property int maxItems: 5
    // Where in the model to begin. Continue Playing starts at 1 when
    // the game at 0 is already the featured one above it — the same
    // card twice, a hand's width apart, reads as a bug.
    property int startIndex: 0
    property var covers: null
    property int selectedIndex: -1

    property string title: "CONTINUE PLAYING"
    property string hint: "click to resume"
    // "played" shows when you last played it and for how long;
    // "added" shows when the ROM landed.
    property string meta: "played"

    // One card size for every shelf on the page. Two rows a finger
    // apart at different sizes reads as an accident, and the narrower
    // card was cutting "Need for Speed - Most Wanted - Bl…" off.
    property real cardWidth: 268
    property real cardHeight: 92
    property real thumbSize: 76
    readonly property real cardGap: 10

    // A cover set in the launcher this session wins here too, so the
    // recent shelf never disagrees with the grid behind it.
    function coverFor(game) {
        return covers ? covers.urlFor(game) : ""
    }

    // Never more than the row can hold. A card half off the edge is
    // worse than one fewer, and the window is resizable.
    readonly property int fits:
        Math.max(1, Math.floor((width + cardGap * scale_)
                               / ((cardWidth + cardGap) * scale_)))
    readonly property int shown:
        model ? Math.max(0, Math.min(maxItems, fits, model.count - startIndex)) : 0
    readonly property bool hasAny: shown > 0
    readonly property int navCount: shown

    function open(index) {
        const game = model.get(index + startIndex)
        if (game)
            detailsRequested(game)
    }

    signal launchRequested(var game)
    signal detailsRequested(var game)
    signal hovered(var game)

    visible: hasAny
    height: hasAny ? (header.height + cards.height + 14 * scale_) : 0
    implicitHeight: height

    Row {
        id: header
        anchors.top: parent.top
        anchors.left: parent.left
        height: 18 * root.scale_
        spacing: 9 * root.scale_

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.title
            font.family: T.font.ui
            font.pixelSize: T.size.micro * root.scale_
            font.weight: Font.Bold
            font.letterSpacing: 1.5 * root.scale_
            color: T.color.textDim
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: root.hint
            visible: text !== ""
            font.family: T.font.ui
            font.pixelSize: 9 * root.scale_
            color: T.color.textDim
            opacity: 0.7
        }
    }

    Row {
        id: cards
        anchors.top: header.bottom
        anchors.topMargin: 9 * root.scale_
        anchors.left: parent.left
        spacing: root.cardGap * root.scale_
        height: root.cardHeight * root.scale_

        Repeater {
            model: root.shown

            delegate: Rectangle {
                id: card
                // .modelData is the Game itself; the row alone is a
                // wrapper with the roles but none of its methods.
                readonly property var game:
                    root.model ? root.model.get(index + root.startIndex) : null

                width: root.cardWidth * root.scale_
                height: root.cardHeight * root.scale_
                radius: T.metric.radius * root.scale_
                color: cardMouse.containsMouse ? T.color.surfaceUp : T.color.surface
                border.width: 1
                border.color: cardMouse.containsMouse || index === root.selectedIndex
                              ? T.color.accent : T.color.stroke
                Behavior on color { ColorAnimation { duration: T.anim.fast } }
                Behavior on border.color { ColorAnimation { duration: T.anim.fast } }

                readonly property bool completed:
                    (game ? game.completed === true : false)

                // thumbnail
                Rectangle {
                    id: thumb
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 7 * root.scale_
                    width: root.thumbSize * root.scale_
                    height: root.thumbSize * root.scale_
                    radius: 8 * root.scale_
                    color: T.color.groundDeep
                    clip: true

                    // Initials until (or unless) artwork loads, as on the
                    // grid: an empty square reads as a broken image.
                    Text {
                        anchors.centerIn: parent
                        visible: thumbArt.status !== Image.Ready
                        text: {
                            if (!card.game || !card.game.title)
                                return "?"
                            var w = String(card.game.title)
                                .replace(/[^A-Za-z0-9 ]/g, " ").trim().split(/\s+/)
                            var out = ""
                            for (var i = 0; i < w.length && out.length < 2; i++)
                                if (w[i].length) out += w[i][0].toUpperCase()
                            return out || "?"
                        }
                        font.family: T.font.ui
                        font.pixelSize: T.size.body * root.scale_
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1 * root.scale_
                        color: T.color.textDim
                    }

                    Image {
                        id: thumbArt
                        anchors.fill: parent
                        source: (card.game && card.game.assets)
                                ? (root.coverFor(card.game)
                                   || card.game.assets.boxFront
                                   || card.game.assets.logo || "") : ""
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        sourceSize.width: Math.round(parent.width * 2)
                    }

                    // resume affordance
                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radius
                        color: T.color.groundDeep
                        opacity: cardMouse.containsMouse ? 0.62 : 0
                        Behavior on opacity { NumberAnimation { duration: T.anim.fast } }
                    }
                    Text {
                        anchors.centerIn: parent
                        text: "▶"
                        font.pixelSize: T.size.large * root.scale_
                        color: T.color.text
                        opacity: cardMouse.containsMouse ? 1 : 0
                        Behavior on opacity { NumberAnimation { duration: T.anim.fast } }
                    }
                }

                // completed tick, matching the grid
                Rectangle {
                    visible: card.completed
                    anchors.top: parent.top
                    anchors.right: parent.right
                    anchors.margins: 6 * root.scale_
                    width: 16 * root.scale_
                    height: width
                    radius: width / 2
                    color: T.color.good
                    z: 2
                    Text {
                        anchors.centerIn: parent
                        text: "✓"
                        font.pixelSize: 9 * root.scale_
                        font.weight: Font.Bold
                        color: T.color.groundDeep
                    }
                }

                Column {
                    anchors.left: thumb.right
                    anchors.leftMargin: 10 * root.scale_
                    anchors.right: parent.right
                    anchors.rightMargin: 10 * root.scale_
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 3 * root.scale_

                    Text {
                        width: parent.width
                        textFormat: Text.PlainText
                        text: card.game ? card.game.title : ""
                        font.family: T.font.ui
                        font.pixelSize: T.size.body * root.scale_
                        font.weight: Font.DemiBold
                        color: T.color.text
                        elide: Text.ElideRight
                        maximumLineCount: 2
                        wrapMode: Text.WordWrap
                    }
                    Text {
                        width: parent.width
                        text: {
                            if (!card.game)
                                return ""
                            // Home mixes consoles, so say which one; the
                            // version only when this console has two.
                            var version = card.game.ambiguous ? card.game.version : ""
                            var parts = []
                            if (card.game.collection && card.game.collection.abbr)
                                parts.push(card.game.collection.abbr)
                            if (version) parts.push(version)
                            if (root.meta === "added") {
                                parts.push(T.lastPlayed(card.game.added))
                            } else {
                                var when = T.lastPlayed(card.game.lastPlayed)
                                var dur = T.playTime(card.game.playTime)
                                if (when) parts.push(when)
                                if (dur) parts.push(dur)
                            }
                            return parts.filter(function(p) { return !!p }).join("  ·  ")
                        }
                        font.family: T.font.ui
                        font.features: T.tabular
                        font.pixelSize: 9 * root.scale_
                        color: cardMouse.containsMouse ? T.color.accent : T.color.textDim
                        elide: Text.ElideRight
                    }
                }

                MouseArea {
                    id: cardMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    cursorShape: Qt.PointingHandCursor
                    onEntered: root.hovered(card.game)
                    onClicked: function(mouse) {
                        // Left resumes, right opens the page — the inverse
                        // of the grid, which is the point of this shelf.
                        if (mouse.button === Qt.RightButton)
                            root.detailsRequested(card.game)
                        else
                            root.launchRequested(card.game)
                    }
                }
            }
        }
    }
}

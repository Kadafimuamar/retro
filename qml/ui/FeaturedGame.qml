import QtQuick
import "../js/Theme.js" as T

// Currently playing: the one game you are in the middle of.
//
// Not simply the last thing launched — the last thing launched that you
// have not marked complete. Finishing something should move this on
// rather than leave the shelf insisting you are still playing it.
Item {
    id: root

    property real scale_: 1.0
    property var game: null
    property var covers: null
    property bool selected: false

    readonly property bool hasGame: game !== null && game !== undefined

    signal launchRequested(var game)
    signal detailsRequested(var game)
    signal hovered(var game)

    visible: hasGame
    height: hasGame ? (header.height + card.height + 14 * scale_) : 0
    implicitHeight: height

    function coverFor(g) { return covers ? covers.urlFor(g) : "" }

    Row {
        id: header
        anchors.top: parent.top
        anchors.left: parent.left
        height: 18 * root.scale_
        spacing: 9 * root.scale_

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "CURRENTLY PLAYING"
            font.family: T.font.ui
            font.pixelSize: T.size.micro * root.scale_
            font.weight: Font.Bold
            font.letterSpacing: 1.5 * root.scale_
            color: T.color.textDim
        }
    }

    Rectangle {
        id: card
        anchors.top: header.bottom
        anchors.topMargin: 9 * root.scale_
        anchors.left: parent.left
        width: Math.min(parent.width, 430 * root.scale_)
        height: 150 * root.scale_
        radius: T.metric.panelRadius * root.scale_
        color: cardMouse.containsMouse ? T.color.surfaceUp : T.color.surface
        border.width: 1
        border.color: cardMouse.containsMouse || root.selected ? T.color.accent : T.color.stroke
        Behavior on color { ColorAnimation { duration: T.anim.fast } }
        Behavior on border.color { ColorAnimation { duration: T.anim.fast } }

        Rectangle {
            id: art
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: 12 * root.scale_
            width: 126 * root.scale_
            height: 126 * root.scale_
            radius: T.metric.cardRadius * root.scale_
            color: T.color.groundDeep
            clip: true

            Image {
                anchors.fill: parent
                source: (root.game && root.game.assets)
                        ? (root.coverFor(root.game)
                           || root.game.assets.boxFront
                           || root.game.assets.logo || "") : ""
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                sourceSize.width: Math.round(parent.width * 2)
            }

            Rectangle {
                anchors.fill: parent
                radius: parent.radius
                color: T.color.groundDeep
                opacity: cardMouse.containsMouse ? 0.6 : 0
                Behavior on opacity { NumberAnimation { duration: T.anim.fast } }
            }
            Text {
                anchors.centerIn: parent
                text: "▶"
                font.pixelSize: T.size.hero * root.scale_
                color: T.color.text
                opacity: cardMouse.containsMouse ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: T.anim.fast } }
            }
        }

        Column {
            anchors.left: art.right
            anchors.leftMargin: 16 * root.scale_
            anchors.right: parent.right
            anchors.rightMargin: 16 * root.scale_
            anchors.verticalCenter: parent.verticalCenter
            spacing: 5 * root.scale_

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: root.game ? root.game.title : ""
                font.family: T.font.display
                font.pixelSize: T.size.large * root.scale_
                font.weight: Font.Bold
                font.letterSpacing: -0.3 * root.scale_
                color: T.color.text
                elide: Text.ElideRight
                maximumLineCount: 2
                wrapMode: Text.WordWrap
            }
            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: (root.game && root.game.collection)
                      ? root.game.collection.name : ""
                font.family: T.font.ui
                font.pixelSize: T.size.small * root.scale_
                color: T.color.textMid
                elide: Text.ElideRight
            }

            Item { width: 1; height: 5 * root.scale_ }

            Text {
                width: parent.width
                text: {
                    if (!root.game)
                        return ""
                    var bits = []
                    var dur = T.playTime(root.game.playTime)
                    if (dur) bits.push(dur + " played")
                    if (root.game.playCount > 0)
                        bits.push(T.plural(root.game.playCount, "session", "sessions"))
                    var when = T.lastPlayed(root.game.lastPlayed)
                    if (when) bits.push(when)
                    return bits.join("  ·  ")
                }
                font.family: T.font.ui
                font.features: T.tabular
                font.pixelSize: 10.5 * root.scale_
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
            onEntered: root.hovered(root.game)
            onClicked: function(mouse) {
                if (mouse.button === Qt.RightButton)
                    root.detailsRequested(root.game)
                else
                    root.launchRequested(root.game)
            }
        }
    }
}

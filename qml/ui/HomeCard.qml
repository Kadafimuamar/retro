import QtQuick
import "../js/Theme.js" as T

// A place to go, on the home screen.
//
// Deliberately not a shelf of games: these open a page of their own
// rather than showing their contents here, so Home stays a short list
// of where you might want to be.
Rectangle {
    id: root

    property real scale_: 1.0
    property string title: ""
    property string detail: ""
    property string glyph: ""
    property string tint: T.color.accent
    property string figure: ""
    property string figureLabel: ""
    property bool selected: false

    signal activated()

    implicitHeight: 92 * scale_
    radius: T.metric.panelRadius * scale_
    color: mouse.containsMouse || selected ? T.color.surfaceUp : T.color.surface
    border.width: 1
    border.color: mouse.containsMouse || selected ? root.tint : T.color.stroke
    Behavior on color { ColorAnimation { duration: T.anim.fast } }
    Behavior on border.color { ColorAnimation { duration: T.anim.fast } }

    Rectangle {
        id: mark
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        anchors.leftMargin: 18 * root.scale_
        width: 44 * root.scale_
        height: width
        radius: width * 0.3
        color: T.color.glassLift
        border.width: 1
        border.color: T.color.lineSoft

        Text {
            anchors.centerIn: parent
            text: root.glyph
            font.family: T.font.ui
            font.pixelSize: T.size.large * root.scale_
            color: root.tint
        }
    }

    Column {
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: mark.right
        anchors.leftMargin: 15 * root.scale_
        anchors.right: tally.left
        anchors.rightMargin: 14 * root.scale_
        spacing: 3 * root.scale_

        Text {
            width: parent.width
            text: root.title
            font.family: T.font.display
            font.pixelSize: T.size.large * root.scale_
            font.weight: Font.Bold
            font.letterSpacing: -0.3 * root.scale_
            color: T.color.text
            elide: Text.ElideRight
        }
        Text {
            width: parent.width
            text: root.detail
            font.family: T.font.ui
            font.pixelSize: T.size.small * root.scale_
            color: T.color.textDim
            elide: Text.ElideRight
        }
    }

    Column {
        id: tally
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: parent.right
        anchors.rightMargin: 20 * root.scale_
        spacing: 1
        visible: root.figure !== ""

        Text {
            anchors.right: parent.right
            text: root.figure
            font.family: T.font.display
            font.features: T.tabular
            font.pixelSize: T.size.title * root.scale_
            font.weight: Font.Bold
            color: root.tint
        }
        Text {
            anchors.right: parent.right
            text: root.figureLabel
            font.family: T.font.ui
            font.pixelSize: 9.5 * root.scale_
            font.weight: Font.Bold
            font.letterSpacing: 1 * root.scale_
            color: T.color.textDim
        }
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.activated()
    }
}

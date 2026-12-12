import QtQuick
import "../js/Theme.js" as T

// The masthead every page that is not the shelf shares: a way back, a
// name, and a line of fact under it.
Item {
    id: root

    property real scale_: 1.0
    property string title: ""
    property string subtitle: ""
    property string backLabel: "Home"

    signal closed()

    implicitHeight: 64 * scale_
    height: implicitHeight

    // An Item, not a Row: a Row positions its children and ignores
    // their anchors, which is why the label was landing on top of the
    // title instead of beside the arrow.
    Item {
        id: back
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        width: backRow.width
        height: backRow.height

        Row {
            id: backRow
            spacing: 7 * root.scale_

            Text {
                text: "←"
                font.pixelSize: T.size.medium * root.scale_
                color: backMouse.containsMouse ? T.color.text : T.color.textMid
            }
            Text {
                textFormat: Text.PlainText
                text: root.backLabel
                font.family: T.font.ui
                font.pixelSize: T.size.small * root.scale_
                color: backMouse.containsMouse ? T.color.text : T.color.textMid
            }
        }

        MouseArea {
            id: backMouse
            anchors.fill: parent
            anchors.margins: -10 * root.scale_
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.closed()
        }
    }

    Column {
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: back.right
        anchors.leftMargin: 22 * root.scale_
        anchors.right: parent.right
        spacing: 2 * root.scale_

        Text {
            width: parent.width
            textFormat: Text.PlainText
            text: root.title
            font.family: T.font.display
            font.pixelSize: T.size.title * root.scale_
            font.weight: Font.Bold
            font.letterSpacing: -0.4 * root.scale_
            color: T.color.text
            elide: Text.ElideRight
        }
        Text {
            width: parent.width
            visible: text !== ""
            textFormat: Text.PlainText
            text: root.subtitle
            font.family: T.font.ui
            font.features: T.tabular
            font.pixelSize: T.size.micro * root.scale_
            color: T.color.textDim
            elide: Text.ElideRight
        }
    }

    Rectangle {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 1
        color: T.color.strokeSoft
    }
}

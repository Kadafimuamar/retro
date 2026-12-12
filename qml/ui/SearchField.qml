import QtQuick
import "../js/Theme.js" as T

// Glass search pill. Click it or press "/" to focus; Escape clears the
// query first and only then gives focus back to the grid.
FocusScope {
    id: root

    property real scale_: 1.0
    property alias text: input.text
    readonly property bool active: input.activeFocus
    signal released()

    function clear() { input.text = "" }
    function take()  { input.forceActiveFocus() }
    function release() { released() }

    implicitHeight: T.metric.pillH * scale_

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: root.active ? T.color.glassPress : T.color.glassSoft
        border.width: 1
        border.color: root.active ? T.color.accent : T.color.stroke
        Behavior on color {
            ColorAnimation { duration: T.anim.fast }
        }
        Behavior on border.color {
            ColorAnimation { duration: T.anim.fast }
        }
    }

    Text {
        id: glass
        anchors.left: parent.left
        anchors.leftMargin: 13 * root.scale_
        anchors.verticalCenter: parent.verticalCenter
        text: "⌕"
        font.family: T.font.ui
        font.pixelSize: T.size.medium * root.scale_
        color: root.active ? T.color.accent : T.color.textDim
    }

    TextInput {
        id: input
        anchors.left: glass.right
        anchors.leftMargin: 8 * root.scale_
        anchors.right: clearBtn.left
        anchors.rightMargin: 6 * root.scale_
        anchors.verticalCenter: parent.verticalCenter
        font.family: T.font.ui
        font.pixelSize: T.size.body * root.scale_
        color: T.color.text
        selectionColor: T.color.accentDeep
        selectedTextColor: T.color.text
        clip: true
        selectByMouse: true

        Text {
            anchors.verticalCenter: parent.verticalCenter
            visible: input.text.length === 0
            text: "Search"
            font.family: T.font.ui
            font.pixelSize: T.size.body * root.scale_
            color: T.color.textDim
        }

        Keys.onEscapePressed: {
            if (input.text.length > 0)
                input.text = ""
            else
                root.release()
        }
        Keys.onReturnPressed: root.release()
        Keys.onEnterPressed: root.release()
    }

    Text {
        id: clearBtn
        anchors.right: parent.right
        anchors.rightMargin: 13 * root.scale_
        anchors.verticalCenter: parent.verticalCenter
        visible: input.text.length > 0
        text: "✕"
        font.family: T.font.ui
        font.pixelSize: T.size.small * root.scale_
        color: clearMouse.containsMouse ? T.color.text : T.color.textDim

        MouseArea {
            id: clearMouse
            anchors.fill: parent
            anchors.margins: -7 * root.scale_
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.clear()
        }
    }

    MouseArea {
        anchors.fill: parent
        anchors.rightMargin: 26 * root.scale_
        cursorShape: Qt.IBeamCursor
        onClicked: root.take()
    }
}

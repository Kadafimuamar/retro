import QtQuick
import "../js/Theme.js" as T

// One facet of the missing-games filter: a chip that opens the values
// it has, each with how many games it would leave.
//
// The options are counted with this facet ignored, so picking one can
// never land you on an empty page.
Item {
    id: root

    property real scale_: 1.0
    property string label: ""
    property var options: []
    property string value: ""

    signal picked(string value)

    implicitWidth: chip.width
    implicitHeight: 30 * scale_
    width: implicitWidth
    height: implicitHeight

    readonly property string shown: {
        if (value === "")
            return label
        for (var i = 0; i < options.length; i++)
            if (options[i].value === value)
                return options[i].label
        return value
    }

    Rectangle {
        id: chip
        height: parent.height
        width: row.width + 22 * root.scale_
        radius: T.metric.radius * root.scale_
        color: root.value !== "" ? T.color.glassPress
             : mouse.containsMouse ? T.color.surfaceUp : "transparent"
        border.width: 1
        border.color: root.value !== "" ? T.color.accent : T.color.line
        Behavior on color { ColorAnimation { duration: T.anim.fast } }

        Row {
            id: row
            anchors.centerIn: parent
            spacing: 7 * root.scale_

            Text {
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: root.shown
                font.family: T.font.ui
                font.pixelSize: T.size.small * root.scale_
                font.weight: root.value !== "" ? Font.DemiBold : Font.Normal
                color: root.value !== "" ? T.color.text : T.color.textMid
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: menu.visible ? "▴" : "▾"
                font.pixelSize: 8 * root.scale_
                color: T.color.textDim
            }
        }

        MouseArea {
            id: mouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: menu.visible = !menu.visible
        }
    }

    // The values, newest count first so the big ones are reachable.
    Rectangle {
        id: menu
        visible: false
        z: 30
        anchors.top: chip.bottom
        anchors.topMargin: 5 * root.scale_
        anchors.left: chip.left
        width: Math.max(chip.width, 210 * root.scale_)
        height: Math.min(300 * root.scale_,
                         list.contentHeight + 10 * root.scale_)
        radius: T.metric.radius * root.scale_
        color: T.color.surface
        border.width: 1
        border.color: T.color.stroke

        ListView {
            id: list
            anchors.fill: parent
            anchors.margins: 5 * root.scale_
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: {
                var out = [{ "value": "", "label": "All " + root.label.toLowerCase(),
                             "count": -1 }]
                var opts = root.options.slice()
                opts.sort(function (a, b) { return b.count - a.count })
                return out.concat(opts)
            }

            delegate: Rectangle {
                width: list.width
                height: 26 * root.scale_
                radius: 6 * root.scale_
                readonly property bool here: modelData.value === root.value
                color: here ? T.color.glassPress
                     : rowMouse.containsMouse ? T.color.glassLift : "transparent"

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: 9 * root.scale_
                    anchors.right: tally.left
                    anchors.rightMargin: 7 * root.scale_
                    textFormat: Text.PlainText
                    text: modelData.label
                    font.family: T.font.ui
                    font.pixelSize: T.size.small * root.scale_
                    color: parent.here ? T.color.text : T.color.textMid
                    elide: Text.ElideRight
                }
                Text {
                    id: tally
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.right: parent.right
                    anchors.rightMargin: 9 * root.scale_
                    visible: modelData.count >= 0
                    text: modelData.count
                    font.family: T.font.ui
                    font.features: T.tabular
                    font.pixelSize: T.size.micro * root.scale_
                    color: T.color.textDim
                }

                MouseArea {
                    id: rowMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.picked(modelData.value)
                        menu.visible = false
                    }
                }
            }
        }
    }
}

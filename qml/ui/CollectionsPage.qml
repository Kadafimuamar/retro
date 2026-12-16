import QtQuick
import "../js/Theme.js" as T

// Every series the catalogue knows, and how far through each you are.
FocusScope {
    id: root

    property real scale_: 1.0
    signal closed()
    signal franchiseRequested(var franchise)

    PageHeader {
        id: head
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        scale_: root.scale_
        title: "Collections"
        subtitle: api.catalogue.loaded
                  ? [api.catalogue.franchises.count + " series",
                     api.catalogue.totalOwned + " of " + api.catalogue.totalGames
                         + " collected",
                     api.catalogue.built
                         ? "catalogue built " + api.catalogue.built : ""]
                        .filter(function(part) { return !!part }).join("  ·  ")
                  : "No catalogue yet"
        onClosed: root.closed()
    }

    Text {
        anchors.centerIn: parent
        width: parent.width * 0.6
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        visible: !api.catalogue.loaded
        text: "Place a catalogue.json beside your library configuration or export, then refresh."
        font.family: T.font.ui
        font.pixelSize: T.size.body * root.scale_
        color: T.color.textDim
    }

    GridView {
        id: grid
        anchors.top: head.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.topMargin: 8 * root.scale_
        anchors.leftMargin: 2 * root.scale_
        anchors.bottomMargin: 10 * root.scale_
        clip: true
        focus: true
        keyNavigationEnabled: true
        visible: api.catalogue.loaded
        boundsBehavior: Flickable.StopAtBounds
        cellWidth: Math.floor(width / Math.max(1, Math.floor(width / (330 * root.scale_))))
        cellHeight: 112 * root.scale_
        model: api.catalogue.franchises

        delegate: Item {
            width: grid.cellWidth
            height: grid.cellHeight
            readonly property bool selected: GridView.isCurrentItem && grid.activeFocus
            readonly property var franchise: modelData

            Rectangle {
                anchors.fill: parent
                anchors.margins: 6 * root.scale_
                radius: T.metric.panelRadius * root.scale_
                color: cardMouse.containsMouse ? T.color.surfaceUp : T.color.surface
                border.width: 1
                border.color: cardMouse.containsMouse || parent.selected ? T.color.accent : T.color.stroke
                Behavior on color { ColorAnimation { duration: T.anim.fast } }
                Behavior on border.color { ColorAnimation { duration: T.anim.fast } }

                Rectangle {
                    id: art
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 12 * root.scale_
                    width: 68 * root.scale_
                    height: width
                    radius: T.metric.cardRadius * root.scale_
                    color: T.color.groundDeep
                    clip: true

                    Image {
                        anchors.fill: parent
                        source: modelData.cover
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        cache: true
                        sourceSize.width: Math.round(parent.width * 2)
                    }
                }

                Column {
                    anchors.left: art.right
                    anchors.leftMargin: 13 * root.scale_
                    anchors.right: parent.right
                    anchors.rightMargin: 14 * root.scale_
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 5 * root.scale_

                    Text {
                        width: parent.width
                        textFormat: Text.PlainText
                        text: modelData.name
                        font.family: T.font.display
                        font.pixelSize: T.size.medium * root.scale_
                        font.weight: Font.Bold
                        color: T.color.text
                        elide: Text.ElideRight
                    }

                    Row {
                        width: parent.width
                        spacing: 7 * root.scale_

                        Text {
                            text: modelData.owned + " / " + modelData.total
                            font.family: T.font.ui
                            font.features: T.tabular
                            font.pixelSize: T.size.small * root.scale_
                            font.weight: Font.DemiBold
                            color: modelData.owned > 0 ? T.color.good : T.color.textMid
                        }
                        Text {
                            text: modelData.missing + " missing"
                            font.family: T.font.ui
                            font.features: T.tabular
                            font.pixelSize: T.size.small * root.scale_
                            color: T.color.textDim
                        }
                    }

                    Rectangle {
                        width: parent.width
                        height: 5 * root.scale_
                        radius: height / 2
                        color: T.color.glassLift

                        Rectangle {
                            width: modelData.owned === 0 ? 0
                                 : Math.max(height, parent.width * modelData.percent / 100)
                            height: parent.height
                            radius: height / 2
                            color: modelData.percent === 100 ? T.color.good : T.color.accent
                            Behavior on width {
                                NumberAnimation { duration: T.anim.slow
                                                  easing.type: Easing.OutCubic }
                            }
                        }
                    }
                }

                Text {
                    anchors.top: parent.top
                    anchors.right: parent.right
                    anchors.margins: 11 * root.scale_
                    text: modelData.percent + "%"
                    font.family: T.font.ui
                    font.features: T.tabular
                    font.pixelSize: T.size.micro * root.scale_
                    font.weight: Font.Bold
                    color: modelData.percent === 100 ? T.color.good : T.color.textDim
                }

                MouseArea {
                    id: cardMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.franchiseRequested(modelData)
                }
            }
        }

        Keys.onPressed: function(event) {
            if (api.keys.isCancel(event)) {
                event.accepted = true
                root.closed()
            } else if (api.keys.isAccept(event) && grid.currentItem && !event.isAutoRepeat) {
                event.accepted = true
                root.franchiseRequested(grid.currentItem.franchise)
            }
        }
    }

    ScrollHint { flick: grid; scale_: root.scale_ }
}

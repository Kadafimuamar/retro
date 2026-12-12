import QtQuick
import "../js/Theme.js" as T

// One release in the catalogue, owned or not.
//
// The same squircle cover the shelf uses, so a collection reads as
// part of the same product. What it adds is the distinction the shelf
// never needs: a game you do not have is dimmed and desaturated, and
// says so.
Item {
    id: root

    property real scale_: 1.0
    property var entry: null
    property bool showFranchise: false
    property bool selected: false

    signal activated(var entry)
    signal wishlistToggled(var entry)

    readonly property bool owned: entry ? entry.owned === true : false

    Rectangle {
        id: card
        anchors.fill: parent
        anchors.margins: 6 * root.scale_
        radius: T.metric.cardRadius * root.scale_
        color: mouse.containsMouse ? T.color.surfaceUp : T.color.glassSoft
        border.width: 1
        border.color: mouse.containsMouse || root.selected ? T.color.accent
                    : root.owned ? T.color.line : T.color.lineSoft
        Behavior on color { ColorAnimation { duration: T.anim.fast } }
        Behavior on border.color { ColorAnimation { duration: T.anim.fast } }

        Rectangle {
            id: art
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.margins: 7 * root.scale_
            height: width
            radius: T.metric.cardRadius * root.scale_
            color: T.color.groundDeep
            clip: true

            Image {
                id: cover
                anchors.fill: parent
                source: root.entry ? root.entry.cover : ""
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                cache: true
                sourceSize.width: Math.round(parent.width * 2)
                // A missing game is present but not yours, and the
                // grid should say which at a glance rather than on
                // reading the label.
                opacity: root.owned ? 1 : 0.34
                Behavior on opacity { NumberAnimation { duration: T.anim.fast } }
            }

            Text {
                anchors.centerIn: parent
                visible: cover.status !== Image.Ready
                textFormat: Text.PlainText
                text: root.entry ? root.entry.name.substring(0, 2).toUpperCase() : ""
                font.family: T.font.display
                font.pixelSize: T.size.large * root.scale_
                font.weight: Font.Bold
                color: T.color.textDim
                opacity: 0.5
            }

            // Owned: a tick, matching the shelf's completed mark.
            Rectangle {
                visible: root.owned
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: 5 * root.scale_
                width: 17 * root.scale_
                height: width
                radius: width / 2
                color: T.color.good
                Text {
                    anchors.centerIn: parent
                    text: "✓"
                    font.pixelSize: 9.5 * root.scale_
                    font.weight: Font.Bold
                    color: T.color.groundDeep
                }
            }

            // Wanted: a star you can toggle without leaving the grid.
            Rectangle {
                visible: !root.owned && (mouse.containsMouse
                         || (root.entry && root.entry.wishlisted))
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.margins: 5 * root.scale_
                width: 19 * root.scale_
                height: width
                radius: width / 2
                color: (root.entry && root.entry.wishlisted)
                       ? T.color.gold : T.color.groundDeep
                opacity: (root.entry && root.entry.wishlisted) ? 1 : 0.72

                Text {
                    anchors.centerIn: parent
                    text: "★"
                    font.pixelSize: 10 * root.scale_
                    color: (root.entry && root.entry.wishlisted)
                           ? T.color.groundDeep : T.color.text
                }
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.wishlistToggled(root.entry)
                }
            }
        }

        Column {
            anchors.top: art.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.topMargin: 6 * root.scale_
            anchors.leftMargin: 9 * root.scale_
            anchors.rightMargin: 9 * root.scale_
            spacing: 1

            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: root.entry ? root.entry.name : ""
                font.family: T.font.ui
                font.pixelSize: T.size.small * root.scale_
                font.weight: Font.DemiBold
                color: root.owned ? T.color.text : T.color.textMid
                elide: Text.ElideRight
                maximumLineCount: 2
                wrapMode: Text.WordWrap
            }
            Text {
                width: parent.width
                textFormat: Text.PlainText
                text: {
                    if (!root.entry)
                        return ""
                    var bits = []
                    if (root.entry.kind === "rerelease") bits.push("port")
                    else if (root.entry.kind === "compilation") bits.push("compilation")
                    else if (root.entry.kind === "extra") bits.push("not a game")
                    if (root.entry.year > 0) bits.push(root.entry.year)
                    bits.push(root.entry.platform)
                    if (root.showFranchise) bits.push(root.entry.franchise)
                    return bits.join("  ·  ")
                }
                font.family: T.font.ui
                font.features: T.tabular
                font.pixelSize: 9.5 * root.scale_
                color: T.color.textDim
                elide: Text.ElideRight
            }
        }

        MouseArea {
            id: mouse
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                if (mouse.button === Qt.RightButton)
                    menu.visible = !menu.visible
                else
                    root.activated(root.entry)
            }
        }

        // The decisions the matcher cannot make for you: it got this
        // one wrong, I own it anyway, this one is not really part of
        // the set. Behind a right-click because none of them is the
        // common case.
        Rectangle {
            id: menu
            visible: false
            z: 40
            anchors.centerIn: parent
            width: 196 * root.scale_
            height: items.height + 10 * root.scale_
            radius: T.metric.radius * root.scale_
            color: T.color.surface
            border.width: 1
            border.color: T.color.stroke

            Column {
                id: items
                anchors.centerIn: parent
                width: parent.width - 10 * root.scale_

                Repeater {
                    model: {
                        if (!root.entry)
                            return []
                        var out = []
                        if (root.entry.ownedByHand)
                            out.push({ "k": "unown", "t": "Not owned after all" })
                        else if (!root.entry.owned)
                            out.push({ "k": "own", "t": "I own this" })
                        else
                            out.push({ "k": "notmine", "t": "This match is wrong" })
                        out.push({ "k": "wish",
                                   "t": root.entry.wishlisted ? "Off the wishlist"
                                                              : "Add to wishlist" })
                        out.push({ "k": "counts",
                                   "t": root.entry.counts ? "Does not count"
                                                          : "Counts again" })
                        return out
                    }

                    delegate: Rectangle {
                        width: items.width
                        height: 28 * root.scale_
                        radius: 6 * root.scale_
                        color: itemMouse.containsMouse ? T.color.glassLift : "transparent"

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.left: parent.left
                            anchors.leftMargin: 10 * root.scale_
                            textFormat: Text.PlainText
                            text: modelData.t
                            font.family: T.font.ui
                            font.pixelSize: T.size.small * root.scale_
                            color: T.color.textMid
                        }

                        MouseArea {
                            id: itemMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                var id = root.entry.id
                                if (modelData.k === "own")
                                    api.catalogue.setOwnedByHand(id, true)
                                else if (modelData.k === "unown")
                                    api.catalogue.clearOverride(id)
                                else if (modelData.k === "notmine")
                                    api.catalogue.setOwnedByHand(id, false)
                                else if (modelData.k === "wish")
                                    api.catalogue.setWishlisted(id, !root.entry.wishlisted)
                                else if (modelData.k === "counts")
                                    api.catalogue.setCounts(id, !root.entry.counts)
                                menu.visible = false
                            }
                        }
                    }
                }
            }
        }
    }
}

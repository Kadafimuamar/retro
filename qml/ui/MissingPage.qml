import QtQuick
import Retro
import "../js/Theme.js" as T

// What you have not collected, from the series you are collecting.
//
// Never the whole of games: the catalogue only contains franchises the
// library knows about, so this is a list of gaps in collections you
// are already keeping, not a shop.
FocusScope {
    id: root

    property real scale_: 1.0
    signal closed()
    signal entryActivated(var entry)

    readonly property var sortModes: [
        { "label": "Release year", "key": "year",    "asc": true  },
        { "label": "Title",        "key": "title",   "asc": true  },
        { "label": "Console",      "key": "console", "asc": true  }
    ]
    property int sortIndex: 0

    CatalogueFilter {
        id: shown
        sourceModel: api.catalogue.all
        have: "missing"
        sortMode: root.sortModes[root.sortIndex].key
        sortAscending: root.sortModes[root.sortIndex].asc
    }

    PageHeader {
        id: head
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        scale_: root.scale_
        title: "Missing Games"
        subtitle: shown.count + " of " + api.catalogue.totalMissing
                  + " missing shown  ·  " + api.catalogue.totalWishlisted
                  + " on your wishlist"
        onClosed: root.closed()
    }

    // ── the filter bar ───────────────────────────────────────────────
    Flow {
        id: bar
        anchors.top: head.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: 12 * root.scale_
        spacing: 8 * root.scale_

        // search
        Rectangle {
            width: 230 * root.scale_
            height: 30 * root.scale_
            radius: T.metric.radius * root.scale_
            color: T.color.glassSoft
            border.width: 1
            border.color: find.activeFocus ? T.color.accent : T.color.lineSoft

            Text {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.leftMargin: 11 * root.scale_
                visible: find.text === ""
                text: "Search missing games"
                font.family: T.font.ui
                font.pixelSize: T.size.small * root.scale_
                color: T.color.textDim
            }
            TextInput {
                id: find
                anchors.fill: parent
                anchors.leftMargin: 11 * root.scale_
                anchors.rightMargin: 11 * root.scale_
                verticalAlignment: TextInput.AlignVCenter
                font.family: T.font.ui
                font.pixelSize: T.size.small * root.scale_
                color: T.color.text
                selectByMouse: true
                clip: true
                onTextChanged: shown.search = text
                Keys.onEscapePressed: { text = ""; grid.forceActiveFocus() }
            }
        }

        FilterChoice {
            scale_: root.scale_
            label: "Console"
            options: shown.consoleOptions()
            value: shown.console
            onPicked: shown.console = value
        }
        FilterChoice {
            scale_: root.scale_
            label: "Franchise"
            options: shown.franchiseOptions()
            value: shown.franchise
            onPicked: shown.franchise = value
        }
        FilterChoice {
            scale_: root.scale_
            label: "Decade"
            options: shown.decadeOptions()
            value: shown.decade
            onPicked: shown.decade = value
        }

        // wishlist / everything
        Rectangle {
            width: wishRow.width + 22 * root.scale_
            height: 30 * root.scale_
            radius: T.metric.radius * root.scale_
            readonly property bool on: shown.have === "wishlist"
            color: on ? T.color.gold : (wishMouse.containsMouse ? T.color.surfaceUp
                                                                : "transparent")
            border.width: 1
            border.color: on ? T.color.gold : T.color.line
            Behavior on color { ColorAnimation { duration: T.anim.fast } }

            Row {
                id: wishRow
                anchors.centerIn: parent
                spacing: 6 * root.scale_
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "★"
                    font.pixelSize: T.size.small * root.scale_
                    color: parent.parent.on ? T.color.bgDeep : T.color.textMid
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Wishlist"
                    font.family: T.font.ui
                    font.pixelSize: T.size.small * root.scale_
                    font.weight: parent.parent.on ? Font.DemiBold : Font.Normal
                    color: parent.parent.on ? T.color.bgDeep : T.color.textMid
                }
            }
            MouseArea {
                id: wishMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: shown.have = (shown.have === "wishlist") ? "missing" : "wishlist"
            }
        }

        // Ports, compilations and demo discs are in the catalogue but
        // are not counted or shown; this is how you see them anyway.
        Rectangle {
            width: extrasText.implicitWidth + 22 * root.scale_
            height: 30 * root.scale_
            radius: T.metric.radius * root.scale_
            color: shown.showExtras ? T.color.glassPress
                 : extrasMouse.containsMouse ? T.color.surfaceUp : "transparent"
            border.width: 1
            border.color: shown.showExtras ? T.color.accent : T.color.line
            Behavior on color { ColorAnimation { duration: T.anim.fast } }
            Text {
                id: extrasText
                anchors.centerIn: parent
                text: shown.showExtras ? "Hide ports & extras" : "Ports & extras"
                font.family: T.font.ui
                font.pixelSize: T.size.small * root.scale_
                color: shown.showExtras ? T.color.text : T.color.textMid
            }
            MouseArea {
                id: extrasMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: shown.showExtras = !shown.showExtras
            }
        }

        // sort
        Rectangle {
            width: sortRow.width + 22 * root.scale_
            height: 30 * root.scale_
            radius: T.metric.radius * root.scale_
            color: sortMouse.containsMouse ? T.color.surfaceUp : "transparent"
            border.width: 1
            border.color: T.color.line

            Row {
                id: sortRow
                anchors.centerIn: parent
                spacing: 7 * root.scale_
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.sortModes[root.sortIndex].label
                    font.family: T.font.ui
                    font.pixelSize: T.size.small * root.scale_
                    color: T.color.textMid
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: shown.sortAscending ? "↑" : "↓"
                    font.pixelSize: T.size.small * root.scale_
                    color: T.color.textDim
                }
            }
            MouseArea {
                id: sortMouse
                anchors.fill: parent
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    if (mouse.button === Qt.RightButton)
                        shown.sortAscending = !shown.sortAscending
                    else
                        root.sortIndex = (root.sortIndex + 1) % root.sortModes.length
                }
            }
        }

        // clear
        Rectangle {
            visible: shown.search !== "" || shown.console !== ""
                     || shown.franchise !== "" || shown.decade !== ""
                     || shown.have !== "missing" || shown.showExtras
            width: clearText.implicitWidth + 22 * root.scale_
            height: 30 * root.scale_
            radius: T.metric.radius * root.scale_
            color: clearMouse.containsMouse ? T.color.surfaceUp : "transparent"
            border.width: 1
            border.color: T.color.lineSoft
            Text {
                id: clearText
                anchors.centerIn: parent
                text: "Clear"
                font.family: T.font.ui
                font.pixelSize: T.size.small * root.scale_
                color: T.color.textDim
            }
            MouseArea {
                id: clearMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    find.text = ""
                    shown.console = ""; shown.franchise = ""
                    shown.decade = ""; shown.have = "missing"
                    shown.showExtras = false
                }
            }
        }
    }

    GridView {
        id: grid
        anchors.top: bar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.topMargin: 12 * root.scale_
        anchors.bottomMargin: 10 * root.scale_
        clip: true
        focus: true
        keyNavigationEnabled: true
        boundsBehavior: Flickable.StopAtBounds
        cellWidth: Math.floor(width / Math.max(1, Math.floor(width / (168 * root.scale_))))
        cellHeight: cellWidth + 42 * root.scale_
        model: shown

        delegate: CatalogueTile {
            width: grid.cellWidth
            height: grid.cellHeight
            scale_: root.scale_
            entry: modelData
            selected: GridView.isCurrentItem && grid.activeFocus
            showFranchise: true
            onActivated: root.entryActivated(entry)
            onWishlistToggled: api.catalogue.setWishlisted(entry.id, !entry.wishlisted)
        }

        Keys.onPressed: function(event) {
            if (api.keys.isCancel(event)) {
                event.accepted = true
                root.closed()
            } else if (grid.currentItem && !event.isAutoRepeat) {
                const entry = grid.currentItem.entry
                if (api.keys.isAccept(event)) {
                    event.accepted = true
                    root.entryActivated(entry)
                } else if (event.key === Qt.Key_F && entry) {
                    event.accepted = true
                    api.catalogue.setWishlisted(entry.id, !entry.wishlisted)
                }
            }
        }
    }

    Text {
        anchors.centerIn: grid
        visible: shown.count === 0
        text: api.catalogue.loaded ? "Nothing missing here." : "No catalogue yet."
        font.family: T.font.ui
        font.pixelSize: T.size.body * root.scale_
        color: T.color.textDim
    }

    ScrollHint { flick: grid; scale_: root.scale_ }
}

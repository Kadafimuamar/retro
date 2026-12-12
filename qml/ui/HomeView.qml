import QtQuick
import "../js/Theme.js" as T

// The home screen: what the collection is, what you are in the middle
// of, and what is new. Scrolls, because it grows.
Flickable {
    id: root

    property real scale_: 1.0
    property var covers: null
    property var currentGame: null     // played, not finished
    property var recentModel: null     // played, newest first
    property var addedModel: null      // every game, newest ROM first

    property int owned: 0
    property int completed: 0
    property int consoles: 0
    property int playable: 0
    property real playTimeTotal: 0
    property string emptyMessage: ""
    property int selectedRow: -1
    property int selectedColumn: 0

    readonly property var navigation: [links, actions, recent, added]

    function selectRow(direction) {
        let next = selectedRow
        if (next < 0 && direction < 0)
            next = navigation.length
        do {
            next += direction
            if (next < 0 || next >= navigation.length)
                return
        } while (navigation[next].navCount === 0)
        selectedRow = next
        const row = navigation[next]
        selectedColumn = Math.min(selectedColumn, row.navCount - 1)
        const bottom = row.y + row.height
        if (row.y < contentY)
            contentY = row.y
        else if (bottom > contentY + height)
            contentY = Math.min(bottom - height, Math.max(0, contentHeight - height))
    }

    Keys.onPressed: function(event) {
        if (event.key === Qt.Key_Up || event.key === Qt.Key_Down) {
            selectRow(event.key === Qt.Key_Down ? 1 : -1)
        } else if (event.key === Qt.Key_Left || event.key === Qt.Key_Right) {
            if (selectedRow < 0)
                selectRow(1)
            else {
                const delta = event.key === Qt.Key_Right ? 1 : -1
                selectedColumn = Math.max(0, Math.min(
                    navigation[selectedRow].navCount - 1, selectedColumn + delta))
            }
        } else if (api.keys.isAccept(event) && !event.isAutoRepeat) {
            if (selectedRow < 0)
                selectRow(1)
            if (selectedRow >= 0 && selectedColumn < navigation[selectedRow].navCount)
                navigation[selectedRow].open(selectedColumn)
        } else if (api.keys.isPageUp(event) || api.keys.isPageDown(event)) {
            const distance = height * 0.85 * (api.keys.isPageUp(event) ? -1 : 1)
            contentY = Math.max(0, Math.min(contentY + distance, contentHeight - height))
        } else {
            return
        }
        event.accepted = true
    }

    signal launchRequested(var game)
    signal detailsRequested(var game)
    signal hovered(var game)
    signal randomRequested()
    signal collectionsRequested()
    signal missingRequested()

    contentWidth: width
    contentHeight: column.height + 24 * scale_
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    flickDeceleration: 4500

    Column {
        id: column
        width: root.width
        spacing: 22 * root.scale_

        HomeStats {
            width: parent.width
            scale_: root.scale_
            owned: root.owned
            completed: root.completed
            consoles: root.consoles
            playable: root.playable
            playTimeTotal: root.playTimeTotal
        }

        // Where else you can go. Buttons, not shelves: each opens a
        // page of its own rather than spilling its contents onto Home.
        Row {
            id: links
            width: parent.width
            spacing: 16 * root.scale_
            visible: api.catalogue.loaded
            readonly property int navCount: visible ? 2 : 0
            function open(index) {
                if (index === 0)
                    root.collectionsRequested()
                else
                    root.missingRequested()
            }

            HomeCard {
                selected: root.activeFocus && root.selectedRow === 0 && root.selectedColumn === 0
                width: (parent.width - 16 * root.scale_) / 2
                scale_: root.scale_
                title: "Collections"
                detail: api.catalogue.franchises.count + " series  ·  "
                        + api.catalogue.totalOwned + " of "
                        + api.catalogue.totalGames + " collected"
                glyph: "◱"
                tint: T.color.accent
                figure: Math.round(api.catalogue.totalGames > 0
                        ? 100 * api.catalogue.totalOwned / api.catalogue.totalGames : 0) + "%"
                figureLabel: "COLLECTED"
                onActivated: root.collectionsRequested()
            }

            HomeCard {
                selected: root.activeFocus && root.selectedRow === 0 && root.selectedColumn === 1
                width: (parent.width - 16 * root.scale_) / 2
                scale_: root.scale_
                title: "Missing Games"
                detail: api.catalogue.totalWishlisted > 0
                        ? api.catalogue.totalWishlisted + " on your wishlist"
                        : "What you have not collected yet"
                glyph: "◌"
                tint: T.color.gold
                figure: String(api.catalogue.totalMissing)
                figureLabel: "MISSING"
                onActivated: root.missingRequested()
            }
        }

        Text {
            width: parent.width
            visible: root.owned === 0
            text: root.emptyMessage || "No games found. Add files to a configured folder and refresh the library."
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            font.family: T.font.ui
            font.pixelSize: T.size.body * root.scale_
            color: T.color.textMid
        }

        // Currently playing and the shuffle sit on one line: one is the
        // game you already chose, the other is for when you have not.
        Item {
            id: actions
            width: parent.width
            height: Math.max(featured.height, shuffle.height)
            visible: featured.visible || shuffle.visible
            readonly property int navCount: (featured.visible ? 1 : 0) + (shuffle.visible ? 1 : 0)
            function open(index) {
                if (index === 0 && featured.visible)
                    root.detailsRequested(root.currentGame)
                else
                    root.randomRequested()
            }

            FeaturedGame {
                id: featured
                width: Math.max(0, parent.width - shuffle.width - 10 * root.scale_)
                selected: root.activeFocus && root.selectedRow === 1 && root.selectedColumn === 0
                scale_: root.scale_
                game: root.currentGame
                covers: root.covers
                onLaunchRequested: function(game) { root.launchRequested(game) }
                onDetailsRequested: function(game) { root.detailsRequested(game) }
                onHovered: function(game) { root.hovered(game) }
            }

            Rectangle {
                id: shuffle
                visible: root.owned > 0
                readonly property bool selected: root.activeFocus && root.selectedRow === 1
                                                 && root.selectedColumn === (featured.visible ? 1 : 0)
                anchors.right: parent.right
                anchors.top: parent.top
                width: shuffleRow.width + 28 * root.scale_
                height: 36 * root.scale_
                radius: T.metric.radius * root.scale_
                color: shuffleMouse.containsMouse ? T.color.surfaceUp : "transparent"
                border.width: 1
                border.color: shuffleMouse.containsMouse || selected ? T.color.accent : T.color.line
                Behavior on color { ColorAnimation { duration: T.anim.fast } }

                Row {
                    id: shuffleRow
                    anchors.centerIn: parent
                    spacing: 8 * root.scale_

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: "⚄"              // die face
                        font.pixelSize: T.size.medium * root.scale_
                        color: shuffleMouse.containsMouse ? T.color.accent : T.color.textMid
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: "Surprise me"
                        font.family: T.font.ui
                        font.pixelSize: T.size.small * root.scale_
                        font.weight: Font.DemiBold
                        color: shuffleMouse.containsMouse ? T.color.text : T.color.textMid
                    }
                }

                MouseArea {
                    id: shuffleMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.randomRequested()
                }
            }
        }

        // Sits where the played shelves would be, because that is the
        // part of the page that is missing. Below "recently added" it
        // reads as a verdict on the shelf above it.
        Item {
            width: parent.width
            height: visible ? 78 * root.scale_ : 0
            visible: root.owned > 0 && !featured.visible

            Column {
                anchors.centerIn: parent
                spacing: 6 * root.scale_

                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "Nothing played yet"
                    font.family: T.font.ui
                    font.pixelSize: T.size.large * root.scale_
                    font.weight: Font.DemiBold
                    color: T.color.textMid
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "Launch something and it will be waiting here."
                    font.family: T.font.ui
                    font.pixelSize: T.size.body * root.scale_
                    color: T.color.textDim
                }
            }
        }
        HomeShelf {
            id: recent
            selectedIndex: root.activeFocus && root.selectedRow === 2 ? root.selectedColumn : -1
            width: parent.width
            scale_: root.scale_
            covers: root.covers
            model: root.recentModel
            // The featured game above is the newest of these, so this
            // row starts after it rather than repeating it a hand's
            // width lower.
            startIndex: root.currentGame ? 1 : 0
            maxItems: 3
            title: "CONTINUE PLAYING"
            hint: "click to resume"
            onLaunchRequested: function(game) { root.launchRequested(game) }
            onDetailsRequested: function(game) { root.detailsRequested(game) }
            onHovered: function(game) { root.hovered(game) }
        }

        HomeShelf {
            id: added
            selectedIndex: root.activeFocus && root.selectedRow === 3 ? root.selectedColumn : -1
            width: parent.width
            scale_: root.scale_
            covers: root.covers
            model: root.addedModel
            maxItems: 5
            title: "RECENTLY ADDED"
            hint: "newest first"
            meta: "added"
            onLaunchRequested: function(game) { root.launchRequested(game) }
            onDetailsRequested: function(game) { root.detailsRequested(game) }
            onHovered: function(game) { root.hovered(game) }
        }

    }
}

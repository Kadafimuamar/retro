import QtQuick
import "../js/Theme.js" as T

// Console rail, on glass. The handheld reference uses a bottom dock for
// categories; 19 systems do not fit in a dock, so on desktop this stays
// a scrollable rail — the one place the translation diverges on purpose.
FocusScope {
    id: root

    property real scale_: 1.0
    property var collectionsModel: null
    property int currentIndex: 0              // 0 = All games
    property bool showEmpty: false
    property var rows: []

    // Rows pinned above the consoles: Home, then Games, then Favourites
    // when at least one game is starred — the rail never carries a row
    // that can only ever be empty.
    //
    // Named rather than compared against 0 and 1 all over the shell.
    // Inserting Home moved every index below it by one, and the places
    // that had to change were the places that had written the number
    // out; these cannot drift the same way next time.
    property int favouriteCount: 0
    readonly property int indexHome: 0
    readonly property int indexGames: 1
    readonly property int indexFavourites: favouriteCount > 0 ? 2 : -1
    readonly property int pinnedCount: 2 + (favouriteCount > 0 ? 1 : 0)
    readonly property bool hasFavourites: favouriteCount > 0

    signal selected(int index)

    // Straight from the library: name, year, art shape, icon and count
    // all arrive together, so there is no second table to keep in step.
    function rebuild() {
        var out = []
        for (var i = 0; i < api.collections.count; i++) {
            var c = api.collections.get(i)
            if (!c) continue
            if (c.count === 0 && !root.showEmpty)
                continue
            out.push({
                // The Collection itself, for the masthead. The flat
                // fields below are what the rail's own delegate reads;
                // without this the header asked a row for a collection
                // it never carried and drew the "ALL" badge over a
                // blank name for every console.
                "collection": c,
                "shortName": c.shortName,
                "name": c.name,
                "year": c.year,
                "order": c.order,
                "count": c.count,
                "addon": c.addon,
                "abbr": c.abbr,
                "brand": c.brand,
                "ratio": c.ratio,
                "icon": c.icon,
                "blocked": c.blocked
            })
        }
        out.sort(function (a, b) {
            if (a.order !== b.order) return a.order - b.order
            return String(a.name).localeCompare(String(b.name))
        })
        root.rows = out
    }

    onShowEmptyChanged: rebuild()
    Component.onCompleted: rebuild()

    // ── glass panel ──────────────────────────────────────────────────
    Rectangle {
        anchors.fill: parent
        radius: T.metric.panelRadius * root.scale_
        color: T.color.glass
        border.width: 1
        border.color: T.color.stroke
    }

    // ── header ───────────────────────────────────────────────────────
    Column {
        id: header
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: T.metric.pad * root.scale_
        anchors.leftMargin: T.metric.pad * root.scale_
        anchors.rightMargin: T.metric.pad * root.scale_
        spacing: 2 * root.scale_

        Text {
            text: "CONSOLES"
            font.family: T.font.ui
            font.pixelSize: T.size.micro * root.scale_
            font.weight: Font.Bold
            font.letterSpacing: 1.6 * root.scale_
            color: T.color.textDim
        }
        Text {
            text: "Oldest first"
            font.family: T.font.ui
            font.pixelSize: T.size.small * root.scale_
            color: T.color.textDim
            opacity: 0.8
        }
    }

    ListView {
        id: list
        anchors.top: header.bottom
        anchors.topMargin: 14 * root.scale_
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: footer.top
        anchors.bottomMargin: 6 * root.scale_
        anchors.leftMargin: 8 * root.scale_
        anchors.rightMargin: 8 * root.scale_
        clip: true
        focus: true
        boundsBehavior: Flickable.StopAtBounds
        currentIndex: root.currentIndex

        // Keep the selected console on screen.
        //
        // The delegate draws its own selected state, so there is no
        // highlight item and the view had no reason to follow
        // currentIndex at all — stepping past the last visible console
        // left the selection somewhere above the fold with the rail
        // sitting still. Obvious the moment you hold R down rather
        // than tapping it.
        //
        // A range rather than a fixed position: the view only moves
        // when the selection would otherwise leave the band, so
        // stepping through the middle of the list does not drag the
        // whole rail with it, and flicking by hand still works.
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: 72 * root.scale_
        preferredHighlightEnd: Math.max(preferredHighlightBegin + 1,
                                        list.height - 72 * root.scale_)
        highlightMoveDuration: 140

        spacing: 2 * root.scale_

        model: root.rows.length + root.pinnedCount

        delegate: Item {
            width: list.width
            height: 48 * root.scale_

            readonly property bool isHome: index === root.indexHome
            readonly property bool isAll: index === root.indexGames
            readonly property bool isFav: index === root.indexFavourites
            readonly property bool isPinned: index < root.pinnedCount
            readonly property var row: isPinned ? null : root.rows[index - root.pinnedCount]
            readonly property bool isCurrent: index === root.currentIndex

            Rectangle {
                anchors.fill: parent
                radius: 12 * root.scale_
                color: isCurrent ? T.color.glassPress
                     : rowMouse.containsMouse ? T.color.glassLift
                     : "transparent"
                Behavior on color {
                    ColorAnimation { duration: T.anim.fast }
                }
            }

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.leftMargin: 7 * root.scale_
                width: 3 * root.scale_
                height: parent.height * 0.46
                radius: 2
                color: T.color.accent
                opacity: isCurrent ? 1 : 0
                Behavior on opacity {
                    NumberAnimation { duration: T.anim.fast }
                }
            }

            // ── console badge ────────────────────────────────────
            ConsoleMark {
                id: badge
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.leftMargin: 15 * root.scale_
                width: 32 * root.scale_
                height: width
                scale_: root.scale_
                active: isCurrent
                dim: !isPinned && !!row && row.count === 0
                abbr: isFav ? "\u2605" : (row ? row.abbr : "?")
                glyph: isHome ? Qt.resolvedUrl("icons/home.svg")
                     : isAll ? Qt.resolvedUrl("icons/games.svg") : ""
                brand: (isHome || isAll) ? "glyph"
                     : isPinned ? "other" : (row ? row.brand : "other")
                // The pinned rows are not consoles, so they keep their
                // drawn mark however many console icons the rail has.
                image: isPinned ? "" : (row ? row.icon : "")
            }

            Item {
                anchors.fill: parent
                anchors.leftMargin: 15 * root.scale_ + badge.width + 11 * root.scale_
                anchors.rightMargin: 12 * root.scale_

                Column {
                    id: labels
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.right: countLabel.left
                    anchors.rightMargin: 8 * root.scale_
                    spacing: 0

                    Row {
                        width: parent.width
                        spacing: 5 * root.scale_

                        Text {
                            id: nameText
                            textFormat: Text.PlainText
                            text: isHome ? "Home" : isAll ? "Games"
                                : isFav ? "Favourites" : (row ? row.name : "")
                            font.family: T.font.ui
                            font.pixelSize: T.size.body * root.scale_
                            font.weight: isCurrent ? Font.DemiBold : Font.Normal
                            color: isCurrent ? T.color.text : T.color.textMid
                            elide: Text.ElideRight
                            width: Math.max(0, labels.width
                                   - (addonBadge.visible ? addonBadge.width + 5 * root.scale_ : 0))
                        }
                        Rectangle {
                            id: addonBadge
                            visible: !isPinned && !!row && row.addon
                            anchors.verticalCenter: parent.verticalCenter
                            width: addonText.implicitWidth + 8 * root.scale_
                            height: 14 * root.scale_
                            radius: 7 * root.scale_
                            color: "transparent"
                            border.width: 1
                            border.color: T.color.textDim
                            Text {
                                id: addonText
                                anchors.centerIn: parent
                                text: "ADD-ON"
                                font.family: T.font.ui
                                font.pixelSize: 8.5 * root.scale_
                                font.letterSpacing: 0.4 * root.scale_
                                font.weight: Font.Bold
                                color: T.color.textDim
                            }
                        }
                    }

                    Text {
                        visible: !isPinned && !!row && row.year > 0
                        text: !isPinned && row ? String(row.year) : ""
                        font.family: T.font.ui
                        font.features: T.tabular
                        font.pixelSize: 10 * root.scale_
                        color: T.color.textDim
                    }
                }

                Text {
                    id: countLabel
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.right: parent.right
                    // Home is a place, not a shelf — a count under it
                    // would be a count of nothing in particular.
                    visible: !isHome
                    // Evaluated even while hidden, so every branch has
                    // to be safe for a pinned row, which has no `row`.
                    text: isHome ? ""
                        : isAll ? (api.allGames ? api.allGames.count : 0)
                        : isFav ? root.favouriteCount
                        : (row ? row.count : "")
                    font.family: T.font.ui
                    font.features: T.tabular
                    font.pixelSize: T.size.micro * root.scale_
                    font.weight: isCurrent ? Font.DemiBold : Font.Medium
                    // A console with nothing in it still earns a number,
                    // but not the same weight of attention as one that
                    // has games — the rail is read by scanning this
                    // column, and a row of equally bright zeroes is
                    // what makes that scan slow.
                    opacity: (!isPinned && row && row.count === 0) ? 0.45 : 1
                    color: isCurrent ? T.color.accent : T.color.textMid
                }
            }

            MouseArea {
                id: rowMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.selected(index)
            }
        }

        Keys.onUpPressed: if (root.currentIndex > 0) root.selected(root.currentIndex - 1)
        Keys.onDownPressed: if (root.currentIndex < root.rows.length + root.pinnedCount - 1) root.selected(root.currentIndex + 1)
    }

    // Twenty-seven consoles never fit, so the rail is always the list
    // most in need of saying where you are in it.
    ScrollHint {
        flick: list
        scale_: root.scale_
        inset: 4
    }

    // ── footer ───────────────────────────────────────────────────────
    Column {
        id: footer
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: T.metric.pad * root.scale_
        spacing: 3 * root.scale_

        Rectangle {
            width: parent.width
            height: 1
            color: T.color.strokeSoft
        }
        Item { width: 1; height: 5 * root.scale_ }

        Text {
            text: T.plural(root.rows.length, "console", "consoles")
            font.family: T.font.ui
            font.features: T.tabular
            font.pixelSize: 10.5 * root.scale_
            color: T.color.textDim
        }
        Text {
            text: T.plural(api.allGames ? api.allGames.count : 0, "game", "games")
            font.family: T.font.ui
            font.features: T.tabular
            font.pixelSize: 10.5 * root.scale_
            color: T.color.textDim
        }
    }
}

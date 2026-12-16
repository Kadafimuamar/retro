import QtQuick
import "../js/Theme.js" as T

// One series, in the order it came out.
FocusScope {
    id: root

    property real scale_: 1.0
    property var franchise: null

    signal closed()
    signal entryActivated(var entry)

    PageHeader {
        id: head
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        scale_: root.scale_
        backLabel: "Collections"
        title: root.franchise ? root.franchise.name : ""
        subtitle: root.franchise
                  ? [root.franchise.owned + " of " + root.franchise.total + " collected",
                     root.franchise.missing + " missing",
                     root.franchise.firstYear > 0
                         ? "since " + root.franchise.firstYear : ""]
                        .filter(function(part) { return !!part }).join("  ·  ")
                  : ""
        onClosed: root.closed()
    }

    // The series' own progress, repeated here so the page stands alone.
    Rectangle {
        id: bar
        anchors.top: head.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: 12 * root.scale_
        height: 6 * root.scale_
        radius: height / 2
        color: T.color.glassLift

        Rectangle {
            width: (root.franchise && root.franchise.owned > 0)
                   ? Math.max(height, parent.width * root.franchise.percent / 100) : 0
            height: parent.height
            radius: height / 2
            color: (root.franchise && root.franchise.percent === 100)
                   ? T.color.good : T.color.accent
            Behavior on width {
                NumberAnimation { duration: T.anim.slow; easing.type: Easing.OutCubic }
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
        model: root.franchise ? root.franchise.games : null

        delegate: CatalogueTile {
            width: grid.cellWidth
            height: grid.cellHeight
            scale_: root.scale_
            entry: modelData
            selected: GridView.isCurrentItem && grid.activeFocus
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

    ScrollHint { flick: grid; scale_: root.scale_ }
}

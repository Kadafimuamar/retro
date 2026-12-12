import QtQuick
import "../js/Theme.js" as T

// Square-tile grid over the blurred artwork. Column count follows the
// available width, so the same theme fills 1440p without a dead gutter.
FocusScope {
    id: root

    property real scale_: 1.0
    property var model: null

    // Height / width of this console's box art. 1.0 for the Game Boy
    // family, ~1.40 for GameCube and Mega Drive, ~0.70 for the landscape
    // US SNES and N64 boxes. Measured, not assumed.
    property real tileRatio: 1.0
    property var covers: null
    property alias currentIndex: grid.currentIndex
    readonly property int count: grid.count

    signal launchRequested(var game)
    signal detailsRequested(var game)
    signal hovered(var game)

    // The filter model returns the Game itself.
    function currentGame() {
        if (!root.model || grid.currentIndex < 0 || grid.currentIndex >= grid.count)
            return null
        return root.model.get(grid.currentIndex)
    }

    GridView {
        id: grid
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right

        // Whole rows only. Snapping lines the TOP of the view up with a
        // row, which leaves the bottom edge to slice whichever row it
        // lands in — so the viewport itself is trimmed to a multiple of
        // the cell height and the last row visible is always a complete
        // one. The remainder becomes padding above the hint bar.
        readonly property int rowsFit:
            Math.max(1, Math.floor((root.height - topMargin) / cellHeight))
        height: Math.min(root.height, topMargin + rowsFit * cellHeight)

        focus: true
        clip: true
        model: root.model
        boundsBehavior: Flickable.StopAtBounds
        // Settle on a row boundary rather than wherever the flick ran
        // out. Without this the grid rests mid-row and the bottom of
        // the viewport slices the covers in half.
        snapMode: GridView.SnapToRow
        cacheBuffer: cellHeight * 3
        currentIndex: 0

        readonly property int gap: Math.round(T.metric.gap * root.scale_)

        // Keep roughly constant tile AREA across consoles, so a landscape
        // SNES box and a tall GameCube case feel equally weighted instead
        // of the wide ones dominating the grid.
        readonly property real targetArea: Math.pow(T.metric.tile * root.scale_, 2)
        readonly property int minTile: Math.round(Math.sqrt(targetArea / Math.max(0.55, root.tileRatio)))

        // Pick the column count, rather than deriving it from the target
        // tile size alone.
        //
        // Taking the first count that fits left the height to chance:
        // whatever was left over after whole rows — up to most of a row
        // — sat at the bottom as dead space. One column more or less
        // changes the tile size by a few percent and can be the
        // difference between five rows and six, so this tries every
        // count whose tiles stay near the designed size and keeps the
        // one that shows the most rows, largest tiles breaking a tie.
        // How far the tile may stray from its designed size to make the
        // rows come out even. A wide band lets this shrink the covers a
        // long way to buy one more row, which is a bad trade; ±10% is
        // enough to absorb the remainder without the grid visibly
        // changing scale.
        readonly property int smallestTile: Math.round(minTile * 0.88)
        readonly property int largestTile:  Math.round(minTile * 1.08)

        readonly property int columns: {
            var usableH = root.height - topMargin
            var bestC = Math.max(1, Math.floor((width - gap) / (minTile + gap)))
            var bestRows = -1, bestW = -1
            for (var c = 1; c <= 40; c++) {
                var tw = Math.floor((width - gap * (c + 1)) / c)
                if (tw < smallestTile)
                    break                      // narrower still, from here on
                if (tw > largestTile)
                    continue                   // too few columns to consider
                var th = Math.max(1, Math.round(tw * root.tileRatio))
                var rows = Math.floor(usableH / (th + gap))
                if (rows < 1)
                    continue
                if (rows > bestRows || (rows === bestRows && tw > bestW)) {
                    bestRows = rows; bestW = tw; bestC = c
                }
            }
            return bestC
        }
        readonly property int tileW: Math.floor((width - gap * (columns + 1)) / columns)
        readonly property int tileH: Math.max(1, Math.round(tileW * root.tileRatio))

        cellWidth: tileW + gap
        cellHeight: tileH + gap

        leftMargin: gap
        rightMargin: gap
        topMargin: gap
        bottomMargin: gap

        flickDeceleration: 4200
        maximumFlickVelocity: 5000
        // Matches the gamepad's fastest repeat (see kMove in
        // Gamepad.cpp). Any slower and holding a direction leaves the
        // cursor trailing the selection and still drifting after you
        // let go.
        highlightMoveDuration: 90

        delegate: Item {
            width: grid.cellWidth
            height: grid.cellHeight

            // Attached properties resolve only on the delegate root.
            readonly property bool isCurrent: GridView.isCurrentItem

            GameCard {
                width: grid.tileW
                height: grid.tileH
                anchors.centerIn: parent
                game: modelData
                scale_: root.scale_
                selected: isCurrent
                covers: root.covers

                onActivated: root.launchRequested(modelData)
                onDetailsRequested: {
                    grid.currentIndex = index
                    root.detailsRequested(modelData)
                }
                onHoverEntered: {
                    grid.currentIndex = index
                    root.hovered(modelData)
                }
            }
        }

        onCurrentIndexChanged: root.hovered(root.currentGame())

        keyNavigationEnabled: true
        keyNavigationWraps: false

        Keys.onPressed: function(event) {
            if (api.keys.isAccept(event) && !event.isAutoRepeat) {
                event.accepted = true
                var g = root.currentGame()
                if (g) root.detailsRequested(g)
                return
            }
            if (api.keys.isDetails(event) && !event.isAutoRepeat) {
                event.accepted = true
                var d = root.currentGame()
                if (d) root.detailsRequested(d)
                return
            }
            if (api.keys.isPageUp(event)) {
                event.accepted = true
                grid.currentIndex = Math.max(0, grid.currentIndex - grid.columns * 4)
                return
            }
            if (api.keys.isPageDown(event)) {
                event.accepted = true
                grid.currentIndex = Math.min(grid.count - 1, grid.currentIndex + grid.columns * 4)
                return
            }
            if (event.key === Qt.Key_Home) {
                event.accepted = true
                grid.currentIndex = 0
                return
            }
            if (event.key === Qt.Key_End) {
                event.accepted = true
                grid.currentIndex = grid.count - 1
                return
            }
        }

    }

    // Slim glass scrollbar — a desktop affordance the handheld has no
    // need for. Fades in while scrolling or hovering.
    //
    // A sibling of the view, not a child: anything declared inside a
    // Flickable is parented into its content item, so it scrolled with
    // the grid and its own geometry fed back into the content extents
    // that position it — a loop Qt reported the moment the view's
    // height stopped being a constant.
    Rectangle {
        anchors.right: grid.right
        anchors.rightMargin: 4 * root.scale_
        width: 5 * root.scale_
        radius: width / 2
        color: T.color.text
        visible: grid.visibleArea.heightRatio < 1
        // Track measured against the component, not the view: the view's
        // own height is a binding that reads this same component's
        // height, and reading it back here closes a loop Qt refuses.
        // The two differ by under a row's worth of padding anyway.
        y: grid.y + grid.visibleArea.yPosition * root.height
        height: Math.max(32 * root.scale_, grid.visibleArea.heightRatio * root.height)
        opacity: grid.moving ? 0.5 : 0.2
        Behavior on opacity {
            NumberAnimation { duration: T.anim.slow }
        }
    }

    // ── empty state ──────────────────────────────────────────────────
    Column {
        anchors.centerIn: parent
        visible: grid.count === 0
        spacing: 8 * root.scale_
        width: Math.min(parent.width * 0.6, 420 * root.scale_)

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "Nothing here"
            font.family: T.font.ui
            font.pixelSize: T.size.large * root.scale_
            font.weight: Font.DemiBold
            color: T.color.text
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: "No game matches the current search. Clear it to see the whole collection."
            font.family: T.font.ui
            font.pixelSize: T.size.body * root.scale_
            color: T.color.textMid
            lineHeight: 1.35
        }
    }

    // Where you are in a hundred covers. See ScrollHint.
    ScrollHint {
        flick: grid
        scale_: root.scale_
    }
}

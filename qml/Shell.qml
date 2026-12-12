import QtQuick
import Retro
import "js/Theme.js" as T
import "js/Sort.js" as Sort
import "ui"

// ── Retro ─────────────────────────────────────────────────────────
// iiSU's visual language on the desktop: the pointed-at game's artwork
// fills the window, blurred, and every control floats on glass above it.
// Controller hints are replaced by real hover/click targets.
FocusScope {
    id: root

    focus: true

    readonly property real scale_: T.scaleFor(root.height)

    property string collectionKey: "home"
    readonly property int collectionIndex: {
        if (collectionKey === "games")
            return sidebar.indexGames
        if (collectionKey === "favourites" && sidebar.hasFavourites)
            return sidebar.indexFavourites
        const index = sidebar.rows.findIndex(row => "console:" + row.shortName === collectionKey)
        return index < 0 ? sidebar.indexHome : sidebar.pinnedCount + index
    }
    property int sortMode: 0
    property bool sortAscending: Sort.defaultAscending(0)
    property bool showEmpty: true   // the rail is a console lineup, not just a filter
    property var detailGame: null
    property var hoverGame: null
    property bool filtersOpen: false

    readonly property bool inDetail: !!detailGame

    // Pages that take over the whole frame: "" is the shelf, the rest
    // are the collection side of the app. The rail, the grid and the
    // dock all hide behind this, so these are not another panel on top
    // of the shelf — they are where you are.
    property string page: ""
    property var openFranchise: null
    readonly property bool pageOpen: page !== ""

    // Home is a place with no shelf behind it; everything else in the
    // rail picks a set of games.
    readonly property bool onHome: collectionIndex === sidebar.indexHome

    // The game whose artwork is on the backdrop and whose name is in the
    // centre pill: the detail page's game, else whatever is pointed at.
    readonly property var focusGame: inDetail ? detailGame : hoverGame

    // Adding Home at the top moved every row below it down by one, so a
    // remembered index from before now names a different console. There
    // is no way to tell which one it meant, so the stamp says which
    // numbering a stored index belongs to and an older one is dropped
    // rather than honoured into the wrong place.
    readonly property int railVersion: 2

    function selectCollection(index) {
        if (index === sidebar.indexGames)
            collectionKey = "games"
        else if (index === sidebar.indexFavourites && sidebar.hasFavourites)
            collectionKey = "favourites"
        else if (index >= sidebar.pinnedCount && sidebar.rows[index - sidebar.pinnedCount])
            collectionKey = "console:" + sidebar.rows[index - sidebar.pinnedCount].shortName
        else
            collectionKey = "home"
        grid.currentIndex = 0
    }

    // Refresh temporarily empties the model before restoring saved stars.
    // Only leave Favourites when the last star really is gone.
    function checkFavourites() {
        if (collectionKey !== "favourites" || api.refreshing || sidebar.hasFavourites)
            return
        collectionKey = "home"
        persist()
        if (grid.activeFocus)
            focusShelf()
    }

    function focusShelf() {
        if (onHome)
            home.forceActiveFocus()
        else
            grid.forceActiveFocus()
    }

    Component.onCompleted: {
        showEmpty = api.memory.has("showEmpty") ? api.memory.get("showEmpty") : true
        if (api.memory.has("collectionKey"))
            collectionKey = api.memory.get("collectionKey")
        else if (api.memory.get("railVersion") === railVersion && api.memory.has("collectionIndex"))
            selectCollection(api.memory.get("collectionIndex"))
        sortMode        = Sort.restore(api.memory.has("sortMode") ? api.memory.get("sortMode") : "")
        sortAscending   = api.memory.has("sortAscending") ? api.memory.get("sortAscending")
                                                          : Sort.defaultAscending(sortMode)
        focusShelf()
    }

    onPageOpenChanged: if (!pageOpen && !inDetail) focusShelf()
    onFiltersOpenChanged: {
        if (filtersOpen)
            filterPanel.forceActiveFocus()
        else if (!inDetail && !pageOpen)
            focusShelf()
    }

    // Completion is a property of the game now, persisted beside the
    // library rather than stringified into a settings blob.
    function isCompleted(game) { return game ? game.completed === true : false }
    function toggleCompleted(game) {
        if (game) game.completed = !game.completed
    }

    // Somewhere to start when you do not know where to start. It opens
    // the page rather than launching: a die roll that drops you
    // straight into an emulator is a worse offer than one that shows
    // you what it picked.
    function openRandom() {
        if (!api.allGames || api.allGames.count === 0)
            return
        var g = api.allGames.get(Math.floor(Math.random() * api.allGames.count))
        if (g)
            openDetail(g)
    }

    // Tapping a catalogue entry opens the game you own, when you own
    // it. Otherwise there is nothing to open — it is a game you do not
    // have — so the star is the only thing it does.
    function gameById(id) {
        for (var i = 0; i < api.allGames.count; i++) {
            var g = api.allGames.get(i)
            if (g && g.id === id)
                return g
        }
        return null
    }

    function openCatalogueEntry(entry) {
        if (entry && entry.matchedGameId)
            openDetail(gameById(entry.matchedGameId))
    }

    function restoreOpenItems() {
        if (detailGame) {
            const restored = gameById(detailGame.id)
            if (restored)
                detailGame = restored
            else
                closeDetail()
        }
        if (page === "franchise" && openFranchise) {
            const name = openFranchise.name
            const franchises = api.catalogue.franchises
            openFranchise = null
            for (let i = 0; i < franchises.count; i++) {
                const franchise = franchises.get(i)
                if (franchise && franchise.name === name) {
                    openFranchise = franchise
                    break
                }
            }
            if (!openFranchise)
                page = "collections"
        }
    }

    function persist() {
        api.memory.set("railVersion", railVersion)
        api.memory.set("collectionIndex", collectionIndex)
        api.memory.set("collectionKey", collectionKey)
        api.memory.set("sortMode", Sort.label(sortMode))
        api.memory.set("sortAscending", sortAscending)
        api.memory.set("showEmpty", showEmpty)
    }

    // ── the shelf ────────────────────────────────────────────────────
    // One filter model, driven by properties. Everything the old build
    // expressed as QML filter objects — search, favourites, genre,
    // decade, franchise, completion — is a property set from here.
    GameFilter {
        id: shownGames
        sourceModel: api.allGames
        collection: {
            if (root.collectionIndex < sidebar.pinnedCount) return ""
            var r = sidebar.rows[root.collectionIndex - sidebar.pinnedCount]
            return (r && r.shortName) ? r.shortName : ""
        }
        favouritesOnly: filterPanel.favouritesOnly
                        || root.collectionIndex === sidebar.indexFavourites
        search: search.text
        genres: filterPanel.genres
        decades: filterPanel.decades
        franchises: filterPanel.franchises
        completion: filterPanel.completion
        sortMode: Sort.key(root.sortMode)
        sortAscending: root.sortAscending
    }

    // Games actually launched, newest first. playCount is the honest
    // test — lastPlayed alone can carry a placeholder date.
    GameFilter {
        id: recentGames
        sourceModel: api.allGames
        playedOnly: true
        sortMode: "lastPlayed"
        sortAscending: false
    }

    // Completion is a flag on the game, so the count is a filter like
    // any other rather than a number kept somewhere in parallel.
    GameFilter {
        id: completedGames
        sourceModel: api.allGames
        completion: "completed"
    }

    // Played but not finished, newest first: the one you are in the
    // middle of is the first row of this.
    GameFilter {
        id: playingGames
        sourceModel: api.allGames
        completion: "playing"
        sortMode: "lastPlayed"
        sortAscending: false
    }

    // Newest ROM file first, which is what "recently added" means here
    // — when it landed on disk, not when it came out.
    GameFilter {
        id: addedGames
        sourceModel: api.allGames
        sortMode: "added"
        sortAscending: false
    }

    GameFilter {
        id: favouriteGames
        sourceModel: api.allGames
        favouritesOnly: true
        sortMode: "franchise"
    }

    // ── covers set from inside the launcher ─────────────────────────
    CoverStore { id: coverStore }

    // ── what the backend has to say ─────────────────────────────────
    Connections {
        target: api
        function onLaunchFailed(message, game) { toast.show(message) }
        function onNotice(text) { toast.show(text) }
        function onRefreshingChanged() { root.checkFavourites() }
        function onLibraryChanged() {
            root.restoreOpenItems()
            sidebar.rebuild()
            filterPanel.tally()
        }
    }

    // ── backdrop ─────────────────────────────────────────────────────
    Backdrop {
        anchors.fill: parent
        game: root.focusGame
        scale_: root.scale_
    }

    // ── top bar ──────────────────────────────────────────────────────
    // Search and sort, and nothing else. The collection pill repeated
    // what the rail already says; the centre pill carried the pointed-at
    // game's wordmark, which is taken out for now. focusGame stays: the
    // blurred Backdrop behind the grid still follows it.
    Item {
        id: topbar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: T.metric.topbarH * root.scale_
        visible: (!root.inDetail) && !root.pageOpen
        z: 5

        // right: search + sort
        Row {
            id: rightRow
            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
            anchors.rightMargin: T.metric.pad * root.scale_
            spacing: 9 * root.scale_

            // Filters sit with the other two controls that change what
            // the grid shows, rather than across the screen in a dock.
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: filterRow.width + 22 * root.scale_
                height: T.metric.pillH * root.scale_
                radius: T.metric.pillRadius * root.scale_
                color: filterMouse.containsMouse ? T.color.glassPress : T.color.glassSoft
                border.width: 1
                border.color: filterPanel.activeCount > 0 ? T.color.accent : T.color.stroke
                Behavior on color { ColorAnimation { duration: T.anim.fast } }

                Row {
                    id: filterRow
                    anchors.centerIn: parent
                    spacing: 7 * root.scale_
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: "\u2692"
                        font.family: T.font.ui
                        font.pixelSize: T.size.small * root.scale_
                        color: filterPanel.activeCount > 0 ? T.color.accent : "#c9a6e8"
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: filterPanel.activeCount > 0
                              ? "Filters " + filterPanel.activeCount : "Filters"
                        font.family: T.font.ui
                        font.pixelSize: T.size.small * root.scale_
                        color: T.color.text
                    }
                }
                MouseArea {
                    id: filterMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.filtersOpen = !root.filtersOpen
                }
            }

            SearchField {
                id: search
                anchors.verticalCenter: parent.verticalCenter
                width: 210 * root.scale_
                height: T.metric.pillH * root.scale_
                scale_: root.scale_
                onTextChanged: if (text.length > 0 && root.onHome)
                    root.selectCollection(sidebar.indexGames)
                onReleased: root.focusShelf()
            }

            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: sortRow.width + 24 * root.scale_
                height: T.metric.pillH * root.scale_
                radius: T.metric.pillRadius * root.scale_
                color: sortMouse.containsMouse ? T.color.glassPress : T.color.glassSoft
                border.width: 1
                border.color: T.color.stroke
                Behavior on color {
                    ColorAnimation { duration: T.anim.fast }
                }

                Row {
                    id: sortRow
                    anchors.centerIn: parent
                    spacing: 7 * root.scale_
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: Sort.label(root.sortMode)
                        font.family: T.font.ui
                        font.pixelSize: T.size.small * root.scale_
                        color: T.color.text
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: root.sortAscending ? "↑" : "↓"
                        font.family: T.font.ui
                        font.pixelSize: T.size.small * root.scale_
                        color: T.color.accent
                    }
                }

                MouseArea {
                    id: sortMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onClicked: function(mouse) {
                        if (mouse.button === Qt.RightButton) {
                            root.sortAscending = !root.sortAscending
                        } else {
                            root.sortMode = Sort.next(root.sortMode)
                            root.sortAscending = Sort.defaultAscending(root.sortMode)
                        }
                        root.persist()
                    }
                }
            }
        }
    }

    // ── console rail ─────────────────────────────────────────────────
    Sidebar {
        id: sidebar
        anchors.top: topbar.bottom
        anchors.left: parent.left
        anchors.bottom: dock.top
        anchors.leftMargin: T.metric.pad * root.scale_
        anchors.bottomMargin: 10 * root.scale_
        anchors.topMargin: 2 * root.scale_
        width: T.metric.railWidth * root.scale_
        scale_: root.scale_
        currentIndex: root.collectionIndex
        favouriteCount: favouriteGames.count
        showEmpty: root.showEmpty
        visible: !root.inDetail && !root.pageOpen
        z: 4

        onHasFavouritesChanged: root.checkFavourites()

        onSelected: function(index) {
            root.selectCollection(index)
            root.persist()
            root.focusShelf()
        }
    }

    // ── console masthead ─────────────────────────────────────────────
    ConsoleHeader {
        id: consoleHeader
        anchors.top: topbar.bottom
        anchors.left: sidebar.right
        anchors.right: parent.right
        anchors.leftMargin: 16 * root.scale_
        anchors.rightMargin: T.metric.pad * root.scale_
        anchors.topMargin: 4 * root.scale_
        height: 64 * root.scale_
        scale_: root.scale_
        visible: !root.inDetail && !root.pageOpen
        z: 4
        isAll: root.collectionIndex < sidebar.pinnedCount
        headingOverride: root.onHome ? "Home"
                       : root.collectionIndex === sidebar.indexFavourites
                       ? "Favourites" : ""
        countVisible: !root.onHome
        // Qt.resolvedUrl, not a bare path: QML resolves a relative url
        // against the file it is written in only for a plain literal,
        // and this is a conditional. Without it the string travels on
        // unresolved and lands against whichever component finally
        // hands it to an Image.
        glyph: root.onHome ? Qt.resolvedUrl("ui/icons/home.svg")
             : root.collectionIndex === sidebar.indexGames
             ? Qt.resolvedUrl("ui/icons/games.svg") : ""
        subtitle: root.onHome ? "Your library" : ""
        gameCount: shownGames.count
        collection: {
            if (root.collectionIndex < sidebar.pinnedCount)
                return null
            var r = sidebar.rows[root.collectionIndex - sidebar.pinnedCount]
            return r ? r.collection : null
        }
    }

    // ── home ────────────────────────────────────────────────────────
    HomeView {
        id: home
        anchors.top: consoleHeader.bottom
        anchors.left: sidebar.right
        anchors.right: parent.right
        anchors.bottom: dock.top
        anchors.leftMargin: 16 * root.scale_
        anchors.rightMargin: T.metric.pad * root.scale_
        anchors.topMargin: 8 * root.scale_
        anchors.bottomMargin: 4 * root.scale_
        scale_: root.scale_
        covers: coverStore
        visible: root.onHome && !root.inDetail && !root.pageOpen
        z: 4

        currentGame: playingGames.count > 0 ? playingGames.get(0) : null
        recentModel: recentGames
        addedModel: addedGames

        owned: api.allGames ? api.allGames.count : 0
        completed: api.completedCount
        playTimeTotal: api.playTimeTotal
        // The ones with something on them. The rail lists all 27 as a
        // lineup, but "117 games across 27 consoles" is not true when
        // seven of them are empty.
        consoles: {
            var n = 0
            for (var i = 0; i < api.collections.count; i++) {
                var c = api.collections.get(i)
                if (c && c.count > 0)
                    n++
            }
            return n
        }
        playable: {
            if (!api.allGames)
                return 0
            var n = 0
            for (var i = 0; i < api.allGames.count; i++) {
                var g = api.allGames.get(i)
                if (g && g.playable)
                    n++
            }
            return n
        }

        onLaunchRequested: function(game) { root.launch(game) }
        onDetailsRequested: function(game) { root.openDetail(game) }
        onHovered: function(game) { root.hoverGame = game }
        onRandomRequested: root.openRandom()
        onCollectionsRequested: root.page = "collections"
        onMissingRequested: root.page = "missing"
        emptyMessage: api.error
    }

    // ── collections and what is missing from them ───────────────────
    Loader {
        id: collectionPage
        anchors.fill: parent
        anchors.leftMargin: T.metric.pad * root.scale_
        anchors.rightMargin: T.metric.pad * root.scale_
        anchors.topMargin: 14 * root.scale_
        anchors.bottomMargin: 10 * root.scale_
        z: 6
        active: root.pageOpen && !root.inDetail
        visible: active
        sourceComponent: root.page === "collections" ? collectionsPage
                       : root.page === "franchise" ? franchisePage
                       : root.page === "missing" ? missingPage : null
        onLoaded: item.forceActiveFocus()
    }

    Component {
        id: collectionsPage
        CollectionsPage {
            scale_: root.scale_
            onClosed: root.page = ""
            onFranchiseRequested: function(franchise) {
                root.openFranchise = franchise
                root.page = "franchise"
            }
        }
    }
    Component {
        id: franchisePage
        FranchisePage {
            scale_: root.scale_
            franchise: root.openFranchise
            onClosed: root.page = "collections"
            onEntryActivated: function(entry) { root.openCatalogueEntry(entry) }
        }
    }
    Component {
        id: missingPage
        MissingPage {
            scale_: root.scale_
            onClosed: root.page = ""
            onEntryActivated: function(entry) { root.openCatalogueEntry(entry) }
        }
    }

    ScrollHint {
        flick: home
        scale_: root.scale_
        z: 5
    }

    // ── grid ─────────────────────────────────────────────────────────
    GameGrid {
        id: grid
        anchors.top: consoleHeader.bottom
        anchors.left: sidebar.right
        anchors.right: parent.right
        anchors.bottom: dock.top
        anchors.leftMargin: 6 * root.scale_
        anchors.rightMargin: T.metric.pad * root.scale_ - 6 * root.scale_
        anchors.bottomMargin: 4 * root.scale_
        scale_: root.scale_
        model: shownGames
        covers: coverStore
        // "All games" mixes every console, so there is no single correct
        // shape; a square cell lets each cover letterbox symmetrically.
        tileRatio: {
            if (root.collectionIndex < sidebar.pinnedCount)
                return 1.0        // mixed consoles: square cells letterbox evenly
            var r = sidebar.rows[root.collectionIndex - sidebar.pinnedCount]
            return (r && r.ratio) ? r.ratio : 1.0
        }
        visible: !root.inDetail && !root.onHome && !root.pageOpen
        focus: true
        z: 3

        onLaunchRequested: function(game) { root.launch(game) }
        onDetailsRequested: function(game) { root.openDetail(game) }
        onHovered: function(game) { root.hoverGame = game }
    }

    // ── bottom dock ──────────────────────────────────────────────────
    // The reference's category dock, reinterpreted as desktop actions.
    Item {
        id: dock
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width
        // Was a 62px bar carrying a pill of seven buttons across the
        // middle. The buttons have moved to the two corners, so this is
        // now only as tall as a line of hint text — and the grid above
        // gets the difference, which is what was clipping the last row
        // of covers.
        height: 34 * root.scale_
        visible: !root.inDetail && !root.pageOpen
        z: 5

        // Pointer hints, where the handheld shows button prompts. Every
        // action the dock used to offer has a key or a click; the two
        // hint lines are merged into one so the right corner is free.
        Text {
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.leftMargin: T.metric.pad * root.scale_
            anchors.right: refreshButton.left
            anchors.rightMargin: T.metric.pad * root.scale_
            textFormat: Text.PlainText
            elide: Text.ElideRight
            // With a pad plugged in the keyboard hints are the wrong
            // advice, so the line says what the buttons do instead.
            // It is also the only way to tell the pad was seen at all.
            text: {
                if (api.pad.connected) {
                    return "✦  " + api.pad.name + "   ·   "
                         + "D-pad moves  ·  A opens  ·  B backs out  ·  "
                         + "X favourites  ·  Y filters  ·  LB/RB change console"
                }
                var bits = ["Click opens", "Right-click plays", "/ searches",
                            "F favourites", "T filters",
                            root.showEmpty ? "H hides empty consoles"
                                           : "H shows all consoles"]
                return bits.join("  ·  ")
            }
            font.family: T.font.ui
            font.pixelSize: 9 * root.scale_
            color: T.color.textDim
        }

        // ── refresh, bottom right ────────────────────────────────────
        Rectangle {
            id: refreshButton
            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
            anchors.rightMargin: T.metric.pad * root.scale_
            width: refreshRow.width + 20 * root.scale_
            height: 26 * root.scale_
            radius: 13 * root.scale_
            color: refreshMouse.containsMouse ? T.color.glassPress : T.color.glassSoft
            border.width: 1
            border.color: refreshMouse.containsMouse ? T.color.stroke : "transparent"
            Behavior on color { ColorAnimation { duration: T.anim.fast } }

            Row {
                id: refreshRow
                anchors.centerIn: parent
                spacing: 6 * root.scale_
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "\u27f3"
                    font.family: T.font.ui
                    font.pixelSize: T.size.small * root.scale_
                    color: "#86d7c4"
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: api.refreshing ? "Refreshing…" : "Refresh library"
                    font.family: T.font.ui
                    font.pixelSize: T.size.small * root.scale_
                    color: T.color.textMid
                }
            }

            MouseArea {
                id: refreshMouse
                anchors.fill: parent
                hoverEnabled: true
                enabled: !api.refreshing
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    api.refreshLibrary()
                }
            }
        }
    }

    // ── filter sheet ─────────────────────────────────────────────────
    FilterPanel {
        id: filterPanel
        anchors.top: consoleHeader.bottom
        anchors.right: parent.right
        anchors.rightMargin: T.metric.pad * root.scale_
        anchors.topMargin: 4 * root.scale_
        width: Math.min(420 * root.scale_, parent.width * 0.4)
        height: Math.min(implicitContentHeight, parent.height * 0.62)
        property real implicitContentHeight: 430 * root.scale_
        scale_: root.scale_
        source: shownGames
        visible: root.filtersOpen && !root.inDetail
        focus: visible
        z: 15

        onClosed: root.filtersOpen = false
        onChanged: grid.currentIndex = 0
    }

    // ── toast ────────────────────────────────────────────────────────
    Rectangle {
        id: toast
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: dock.top
        anchors.bottomMargin: 14 * root.scale_
        width: Math.min(root.width - 24 * root.scale_, toastText.implicitWidth + 30 * root.scale_)
        height: toastText.height + 18 * root.scale_
        radius: 17 * root.scale_
        color: T.color.glass
        border.width: 1
        border.color: T.color.stroke
        opacity: 0
        visible: opacity > 0.01
        z: 20

        property alias text: toastText.text
        function show(msg) {
            toastText.text = msg
            opacity = 1
            hideTimer.restart()
        }

        Text {
            id: toastText
            anchors.centerIn: parent
            width: parent.width - 30 * root.scale_
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            horizontalAlignment: Text.AlignHCenter
            font.family: T.font.ui
            font.pixelSize: T.size.small * root.scale_
            color: T.color.text
        }

        Behavior on opacity {
            NumberAnimation { duration: T.anim.normal }
        }
        Timer {
            id: hideTimer
            interval: 2600
            onTriggered: toast.opacity = 0
        }
    }

    // ── detail page ──────────────────────────────────────────────────
    GameDetail {
        id: detail
        anchors.fill: parent
        scale_: root.scale_
        game: root.detailGame
        covers: coverStore
        visible: root.inDetail
        focus: root.inDetail
        z: 10

        completed: root.detailGame ? root.detailGame.completed : false
        onClosed: root.closeDetail()
        onLaunchRequested: function(game) { root.launch(game) }
        onCompletionToggled: function(game) { root.toggleCompleted(game) }
    }

    // ── actions ──────────────────────────────────────────────────────
    function launch(game) {
        if (game)
            game.launch()
    }

    function openDetail(game) {
        if (!game)
            return
        detailGame = game
        detail.forceActiveFocus()
    }

    function closeDetail() {
        detailGame = null
        if (pageOpen && collectionPage.item)
            collectionPage.item.forceActiveFocus()
        else
            focusShelf()
    }


    // ── global keys ──────────────────────────────────────────────────
    Keys.onPressed: function(event) {
        if (root.inDetail || root.pageOpen || search.active)
            return

        if (event.key === Qt.Key_F5 && !event.isAutoRepeat) {
            event.accepted = true
            api.refreshLibrary()
            return
        }

        if (event.key === Qt.Key_Slash && !event.isAutoRepeat) {
            event.accepted = true
            search.take()
            return
        }
        if (event.key === Qt.Key_S && !event.isAutoRepeat) {
            event.accepted = true
            root.sortMode = Sort.next(root.sortMode)
            root.sortAscending = Sort.defaultAscending(root.sortMode)
            root.persist()
            return
        }
        if (api.keys.isFilters(event) && !event.isAutoRepeat) {
            event.accepted = true
            root.filtersOpen = !root.filtersOpen
            return
        }
        // Favourite had no shortcut while the dock carried a button for
        // it. It does now, since the button is gone.
        if (grid.activeFocus && event.key === Qt.Key_F && !event.isAutoRepeat) {
            event.accepted = true
            var fg = grid.currentGame()
            if (fg) fg.favorite = !fg.favorite
            return
        }
        if (event.key === Qt.Key_H && !event.isAutoRepeat) {
            event.accepted = true
            root.showEmpty = !root.showEmpty
            root.persist()
            return
        }
        if (api.keys.isCancel(event) && !event.isAutoRepeat) {
            event.accepted = true
            if (root.filtersOpen)
                root.filtersOpen = false
            else if (search.text.length > 0)
                search.clear()
            return
        }
        if (api.keys.isPrevPage(event)) {
            event.accepted = true
            if (root.collectionIndex > 0) {
                root.selectCollection(root.collectionIndex - 1)
                root.persist()
                root.focusShelf()
            }
            return
        }
        if (api.keys.isNextPage(event)) {
            event.accepted = true
            if (root.collectionIndex < sidebar.rows.length + sidebar.pinnedCount - 1) {
                root.selectCollection(root.collectionIndex + 1)
                root.persist()
                root.focusShelf()
            }
            return
        }
    }

    Connections {
        target: shownGames
        function onCountChanged() {
            if (grid.currentIndex >= shownGames.count)
                grid.currentIndex = Math.max(0, shownGames.count - 1)
        }
    }
}

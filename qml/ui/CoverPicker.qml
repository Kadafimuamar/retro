import QtQuick
import Qt.labs.folderlistmodel
import "../js/Theme.js" as T

// Browse local images or choose an iiDB cover after an explicit search.
FocusScope {
    id: root

    property real scale_: 1.0
    property var game: null
    property bool canReset: false

    signal picked(string fileUrl)
    // An iiDB cover is not a file yet. It is a row in api.iidb.results,
    // and the backend fetches it at full size when you commit to one.
    signal pickedRemote(int index)
    signal resetRequested()
    signal cancelled()

    // Where to start, and the shelf down the left. Pictures is the first
    // guess; the rest are one click away rather than a path to retype.
    readonly property string home: api.home

    // Folders worth watching for something you just saved. Recent pools
    // the images sitting directly in these, newest first.
    readonly property var recentSources: [
        home + "/Downloads", home + "/Pictures", home + "/Desktop"
    ]
    readonly property var places: [
        { "name": "iiDB",      "path": "", "iidb": true },
        { "name": "Recent",    "path": "", "recent": true },
        { "name": "Pictures",  "path": home + "/Pictures" },
        { "name": "Downloads", "path": home + "/Downloads" },
        { "name": "Desktop",   "path": home + "/Desktop" },
        { "name": "Home",      "path": home }
    ]

    property string folder: ""
    // Recent is a pool, not a place on disk, and iiDB is not on this
    // machine at all, so each needs its own flag rather than a path the
    // rest of the browsing code could follow.
    property bool recentMode: false
    property bool iidbMode: false

    onVisibleChanged: if (!visible && keyField) keyField.clear()

    // One way to read a cell whichever model is driving the grid.
    function entryAt(i) {
        if (iidbMode) {
            if (i < 0 || i >= iidbModel.count)
                return null
            return { "isDir": false, "url": String(iidbModel.get(i).fileURL),
                     "remote": true, "index": i }
        }
        if (recentMode) {
            if (i < 0 || i >= recentModel.count)
                return null
            var e = recentModel.get(i)
            return { "isDir": false, "url": String(e.fileURL), "path": "" }
        }
        if (i < 0 || i >= files.count)
            return null
        return { "isDir": files.get(i, "fileIsDir") === true,
                 "url": String(files.get(i, "fileURL")),
                 "path": String(files.get(i, "filePath")) }
    }

    // Whether the highlighted cell is a folder, so the action button can
    // say "Open folder" rather than promising to use one as a cover.
    readonly property bool currentIsDir: {
        if (recentMode || iidbMode)
            return false
        var e = entryAt(grid.currentIndex)
        return e !== null && e.isDir
    }

    function open(game_) {
        game = game_
        if (iidbMode || (folder === "" && !recentMode))
            showRecent()
        visible = true
        grid.forceActiveFocus()
    }

    function showRecent() {
        if (iidbMode)
            api.iidb.clear()
        recentMode = true
        iidbMode = false
        grid.currentIndex = 0
        grid.positionViewAtBeginning()
        rebuildRecent()
    }

    function showIidb() {
        if (iidbMode)
            return
        iidbMode = true
        recentMode = false
        grid.currentIndex = 0
        grid.positionViewAtBeginning()
        titleField.text = game ? game.title : ""
    }

    function searchIidb() {
        if (!api.iidb.hasKey) {
            api.iidb.setSessionKey(keyField.text)
            keyField.clear()
        }
        api.iidb.searchFor(game, titleField.text)
        grid.forceActiveFocus()
    }

    function localUrl(path) {
        return path ? "file://" + path.split("/").map(encodeURIComponent).join("/") : ""
    }

    function goTo(path) {
        if (iidbMode)
            api.iidb.clear()
        recentMode = false
        iidbMode = false
        folder = String(path)
        grid.currentIndex = 0
        grid.positionViewAtBeginning()
    }

    function goUp() {
        if (recentMode || iidbMode)
            return                      // a pool has nothing above it
        var trimmed = folder.replace(/\/+$/, "")
        var cut = trimmed.lastIndexOf("/")
        if (cut > 0)
            goTo(trimmed.substring(0, cut))
        else if (cut === 0)
            goTo("/")
    }

    function activate(index) {
        var e = entryAt(index)
        if (e === null)
            return
        if (e.isDir)
            goTo(e.path)
        else if (e.remote === true) {
            if (api.iidb.selectingTitle)
                api.iidb.openTitle(e.index)
            else if (!api.iidb.busy)
                root.pickedRemote(e.index)
        }
        else
            root.picked(e.url)
    }

    readonly property var imageFilters:
        ["*.png", "*.jpg", "*.jpeg", "*.webp", "*.bmp", "*.gif"]

    // ── the folder being browsed ─────────────────────────────────────
    // Everything newest first, folders included. Sorting by type put
    // the oldest file last in a list of forty folders, so an image
    // saved this morning was nowhere near the top of Downloads; and
    // grouping folders first only moved the problem, because the
    // folders are the bulk of what is in there. You came here to pick
    // a picture, so the most recent thing wins whatever kind it is.
    FolderListModel {
        id: files
        folder: root.localUrl(root.folder)
        showDirs: true
        showDirsFirst: false
        showDotAndDotDot: false
        showHidden: false
        sortField: FolderListModel.Time
        sortReversed: true
        caseSensitive: false
        nameFilters: root.imageFilters
    }

    // ── Recent ───────────────────────────────────────────────────────
    // Downloads is full of folders, so the thing you saved a minute ago
    // was nowhere near the top of it. This pools the images sitting
    // directly in the usual places and puts the newest first, which is
    // what "I just downloaded a cover" actually means.
    ListModel { id: recentModel }

    Repeater {
        id: sources
        model: root.recentSources
        delegate: Item {
            readonly property alias files: src
            FolderListModel {
                id: src
                folder: root.localUrl(modelData)
                showDirs: false
                showDotAndDotDot: false
                showHidden: false
                sortField: FolderListModel.Time
                sortReversed: true
                caseSensitive: false
                nameFilters: root.imageFilters
                onStatusChanged: if (status === FolderListModel.Ready && root.recentMode)
                                     root.rebuildRecent()
            }
        }
    }

    // How many to pool. Enough to scroll through, few enough that the
    // grid is not decoding hundreds of thumbnails nobody will look at.
    readonly property int recentLimit: 60

    function rebuildRecent() {
        var all = []
        for (var s = 0; s < sources.count; s++) {
            var m = sources.itemAt(s)
            if (!m || m.files.status !== FolderListModel.Ready)
                continue
            for (var i = 0; i < m.files.count; i++) {
                all.push({
                    "fileName": String(m.files.get(i, "fileName")),
                    "fileURL": String(m.files.get(i, "fileURL")),
                    "fileIsDir": false,
                    "when": T.lastPlayed(m.files.get(i, "fileModified")),
                    "stamp": m.files.get(i, "fileModified").getTime()
                })
            }
        }
        all.sort(function (a, b) { return b.stamp - a.stamp })
        recentModel.clear()
        for (var k = 0; k < all.length && k < recentLimit; k++)
            recentModel.append(all[k])
    }

    // ── what iiDB has ────────────────────────────────────────────────
    // api.iidb.results reshaped into the roles the grid delegate
    // already reads, so a cover on a server and a cover in Downloads
    // draw through the same code. fileURL is the thumbnail — a few
    // hundred pixels wide, which is all a grid of candidates needs. The
    // full-size image is fetched once, for the one you choose.
    ListModel { id: iidbModel }

    function rebuildIidb() {
        iidbModel.clear()
        var rows = api.iidb.results
        for (var i = 0; i < rows.length; i++) {
            var r = rows[i]
            var where = r.platform || ""
            if (r.region && r.region !== "")
                where = where === "" ? r.region : where + " · " + r.region
            iidbModel.append({
                "fileName": String(r.title || ""),
                "fileURL": "",
                "fileIsDir": false,
                "when": where
            })
        }
    }

    Connections {
        target: api.iidb
        function onResultsChanged() {
            root.rebuildIidb()
            if (root.iidbMode) {
                grid.currentIndex = 0
                grid.positionViewAtBeginning()
            }
        }
        function onPreviewChanged(index, source) {
            if (index >= 0 && index < iidbModel.count)
                iidbModel.setProperty(index, "fileURL", source)
        }
    }

    // ── scrim ────────────────────────────────────────────────────────
    Rectangle {
        anchors.fill: parent
        color: "#E60B0D11"
        MouseArea {
            anchors.fill: parent
            onClicked: root.cancelled()
        }
    }

    // ── panel ────────────────────────────────────────────────────────
    Rectangle {
        id: panel
        anchors.centerIn: parent
        width: Math.min(parent.width - 120 * root.scale_, 1060 * root.scale_)
        height: Math.min(parent.height - 110 * root.scale_, 700 * root.scale_)
        radius: T.metric.panelRadius * root.scale_
        color: T.color.surface
        border.width: 1
        border.color: T.color.stroke

        // Swallow clicks so the scrim behind does not close the picker.
        MouseArea { anchors.fill: parent }

        // ── header ───────────────────────────────────────────────────
        Item {
            id: head
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: (root.iidbMode ? 112 : 62) * root.scale_

            Column {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.leftMargin: 22 * root.scale_
                anchors.right: closeBtn.left
                anchors.rightMargin: 16 * root.scale_
                spacing: 3 * root.scale_

                Text {
                    textFormat: Text.PlainText
                    text: root.game ? "Cover for " + root.game.title : "Choose a cover"
                    font.family: T.font.ui
                    font.pixelSize: T.size.large * root.scale_
                    font.weight: Font.DemiBold
                    color: T.color.text
                    elide: Text.ElideRight
                    width: parent.width
                }
                Text {
                    visible: !root.iidbMode
                    textFormat: Text.PlainText
                    text: root.recentMode
                          ? "Newest images from Downloads, Pictures and Desktop"
                          : root.folder
                    // The only place left that is genuinely machine
                    // text. A path wants the column a monospace gives
                    // it; the sentence that replaces it does not.
                    font.family: root.recentMode ? T.font.ui : T.font.mono
                    font.pixelSize: T.size.micro * root.scale_
                    color: T.color.textDim
                    elide: Text.ElideLeft
                    width: parent.width
                }

                Rectangle {
                    visible: root.iidbMode && !api.iidb.hasKey
                    width: Math.min(parent.width, 260 * root.scale_)
                    height: 22 * root.scale_
                    radius: 6 * root.scale_
                    color: T.color.glassSoft
                    border.width: 1
                    border.color: keyField.activeFocus ? T.color.accent : T.color.lineSoft

                    Text {
                        anchors.fill: keyField
                        verticalAlignment: Text.AlignVCenter
                        visible: keyField.text === ""
                        text: "iiDB API key for this session"
                        font.family: T.font.ui
                        font.pixelSize: T.size.micro * root.scale_
                        color: T.color.textDim
                    }

                    TextInput {
                        id: keyField
                        anchors.fill: parent
                        anchors.margins: 3 * root.scale_
                        verticalAlignment: TextInput.AlignVCenter
                        maximumLength: 1024
                        echoMode: TextInput.Password
                        font.family: T.font.ui
                        font.pixelSize: T.size.micro * root.scale_
                        color: T.color.text
                        clip: true
                        onAccepted: root.searchIidb()
                    }
                }

                Row {
                    visible: root.iidbMode
                    spacing: 10 * root.scale_
                    width: parent.width

                    Rectangle {
                        width: Math.max(20, Math.min(260 * root.scale_,
                                                    parent.width - 228 * root.scale_))
                        height: 22 * root.scale_
                        radius: 6 * root.scale_
                        color: T.color.glassSoft
                        border.width: 1
                        border.color: titleField.activeFocus ? T.color.accent
                                                             : T.color.lineSoft

                        TextInput {
                            id: titleField
                            anchors.fill: parent
                            anchors.leftMargin: 8 * root.scale_
                            anchors.rightMargin: 8 * root.scale_
                            verticalAlignment: TextInput.AlignVCenter
                            maximumLength: 200
                            font.family: T.font.ui
                            font.pixelSize: T.size.micro * root.scale_
                            color: T.color.text
                            selectByMouse: true
                            clip: true
                            onAccepted: root.searchIidb()
                        }
                    }

                    Rectangle {
                        width: 62 * root.scale_
                        height: 22 * root.scale_
                        radius: 6 * root.scale_
                        color: T.color.accent
                        opacity: api.iidb.busy ? 0.5 : 1
                        Text {
                            anchors.centerIn: parent
                            text: "Search"
                            font.family: T.font.ui
                            font.pixelSize: T.size.micro * root.scale_
                            color: T.color.groundDeep
                        }
                        MouseArea {
                            anchors.fill: parent
                            enabled: !api.iidb.busy
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.searchIidb()
                        }
                    }
                    Rectangle {
                        width: 122 * root.scale_
                        height: 22 * root.scale_
                        radius: 6 * root.scale_
                        color: T.color.glassSoft
                        Text {
                            anchors.centerIn: parent
                            text: api.iidb.assetType === "boxart" ? "Original box art" : "iiSU covers"
                            font.family: T.font.ui
                            font.pixelSize: T.size.micro * root.scale_
                            color: T.color.text
                        }
                        MouseArea {
                            anchors.fill: parent
                            enabled: !api.iidb.busy
                            cursorShape: Qt.PointingHandCursor
                            onClicked: api.iidb.assetType = api.iidb.assetType === "boxart"
                                                           ? "iisu_boxart" : "boxart"
                        }
                    }
                }

                Text {
                    visible: root.iidbMode
                    text: "Artwork source: iiDB"
                    font.family: T.font.ui
                    font.pixelSize: T.size.micro * root.scale_
                    font.underline: true
                    color: T.color.accent
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: Qt.openUrlExternally("https://iidb.iisu.network/")
                    }
                }
            }

            Rectangle {
                id: closeBtn
                anchors.verticalCenter: parent.verticalCenter
                anchors.right: parent.right
                anchors.rightMargin: 18 * root.scale_
                width: 30 * root.scale_
                height: width
                radius: width / 2
                color: closeMouse.containsMouse ? T.color.surfaceUp : "transparent"
                Text {
                    anchors.centerIn: parent
                    text: "✕"
                    font.pixelSize: T.size.body * root.scale_
                    color: T.color.textMid
                }
                MouseArea {
                    id: closeMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.cancelled()
                }
            }

            Rectangle {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: T.color.strokeSoft
            }
        }

        // ── places ───────────────────────────────────────────────────
        Column {
            id: rail
            anchors.top: head.bottom
            anchors.left: parent.left
            anchors.topMargin: 14 * root.scale_
            anchors.leftMargin: 14 * root.scale_
            width: 150 * root.scale_
            spacing: 2 * root.scale_

            Repeater {
                model: root.places
                delegate: Rectangle {
                    width: rail.width
                    height: 34 * root.scale_
                    radius: 9 * root.scale_
                    readonly property bool here: modelData.iidb === true
                        ? root.iidbMode
                        : modelData.recent === true
                        ? root.recentMode
                        : (!root.recentMode && !root.iidbMode
                           && root.folder === modelData.path)
                    color: here ? T.color.glassPress
                         : placeMouse.containsMouse ? T.color.glassLift
                         : "transparent"
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.left: parent.left
                        anchors.leftMargin: 12 * root.scale_
                        text: modelData.name
                        font.family: T.font.ui
                        font.pixelSize: T.size.body * root.scale_
                        color: parent.here ? T.color.text : T.color.textMid
                    }
                    MouseArea {
                        id: placeMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: modelData.iidb === true ? root.showIidb()
                                 : modelData.recent === true ? root.showRecent()
                                 : root.goTo(modelData.path)
                    }
                }
            }

            Item { width: 1; height: 8 * root.scale_ }

            Rectangle {
                width: rail.width
                height: 34 * root.scale_
                radius: 9 * root.scale_
                visible: !root.recentMode && !root.iidbMode
                color: upMouse.containsMouse ? T.color.glassLift : "transparent"
                border.width: 1
                border.color: T.color.lineSoft
                Text {
                    anchors.centerIn: parent
                    text: "↑  Up a folder"
                    font.family: T.font.ui
                    font.pixelSize: T.size.small * root.scale_
                    color: T.color.textMid
                }
                MouseArea {
                    id: upMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.goUp()
                }
            }
        }

        // ── thumbnails ───────────────────────────────────────────────
        GridView {
            id: grid
            anchors.top: head.bottom
            anchors.left: rail.right
            anchors.right: parent.right
            anchors.bottom: foot.top
            anchors.margins: 14 * root.scale_
            clip: true
            focus: true
            cellWidth: 148 * root.scale_
            cellHeight: 162 * root.scale_
            boundsBehavior: Flickable.StopAtBounds
            model: root.iidbMode ? iidbModel
                 : root.recentMode ? recentModel : files

            delegate: Item {
                width: grid.cellWidth
                height: grid.cellHeight
                readonly property bool isCurrent: GridView.isCurrentItem

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 5 * root.scale_
                    radius: T.metric.cardRadius * root.scale_
                    color: isCurrent ? T.color.glassPress
                         : cellMouse.containsMouse ? T.color.glassLift
                         : T.color.glassSoft
                    border.width: 1
                    border.color: isCurrent ? T.color.accent : T.color.lineSoft
                    Behavior on color { ColorAnimation { duration: T.anim.fast } }

                    // Folder, drawn rather than thumbnailed. A glyph
                    // would have to be an emoji to read as a folder, and
                    // those come out full-colour against a flat panel.
                    Item {
                        anchors.centerIn: parent
                        anchors.verticalCenterOffset: -10 * root.scale_
                        visible: fileIsDir
                        width: 46 * root.scale_
                        height: 36 * root.scale_

                        Rectangle {      // tab
                            anchors.top: parent.top
                            anchors.left: parent.left
                            width: parent.width * 0.44
                            height: parent.height * 0.26
                            radius: 3 * root.scale_
                            color: T.color.textDim
                            opacity: 0.55
                        }
                        Rectangle {      // body
                            anchors.bottom: parent.bottom
                            anchors.left: parent.left
                            anchors.right: parent.right
                            height: parent.height * 0.82
                            radius: 5 * root.scale_
                            color: T.color.textDim
                            opacity: 0.4
                        }
                    }

                    Image {
                        anchors.fill: parent
                        anchors.margins: 8 * root.scale_
                        anchors.bottomMargin:
                            (root.recentMode || root.iidbMode ? 36 : 26) * root.scale_
                        visible: !fileIsDir
                        source: fileIsDir ? "" : api.covers.localPreviewUrl(fileURL)
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        // iiDB previews arrive as validated in-memory images.
                        cache: root.iidbMode
                        sourceSize.width: Math.round(grid.cellWidth * 1.4)
                        sourceSize.height: Math.round(grid.cellHeight * 1.4)
                    }

                    Column {
                        anchors.bottom: parent.bottom
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.margins: 7 * root.scale_
                        spacing: 1

                        Text {
                            width: parent.width
                            horizontalAlignment: Text.AlignHCenter
                            textFormat: Text.PlainText
                            text: fileName
                            font.family: T.font.ui
                            font.pixelSize: 9.5 * root.scale_
                            color: isCurrent ? T.color.text : T.color.textDim
                            elide: Text.ElideMiddle
                        }
                        // When it landed, so "the one I just saved" is
                        // identifiable without reading hashed filenames.
                        Text {
                            width: parent.width
                            horizontalAlignment: Text.AlignHCenter
                            visible: (root.recentMode || root.iidbMode) && text !== ""
                            textFormat: Text.PlainText
                            text: (root.recentMode || root.iidbMode)
                                  ? (model.when || "") : ""
                            font.family: T.font.ui
                            font.features: T.tabular
                            font.pixelSize: 8 * root.scale_
                            color: T.color.textDim
                            opacity: 0.75
                            elide: Text.ElideRight
                        }
                    }
                }

                MouseArea {
                    id: cellMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: grid.currentIndex = index
                    onDoubleClicked: root.activate(index)
                }
            }

            // An empty folder must say so rather than look broken.
            Text {
                anchors.centerIn: parent
                width: parent.width - 60 * root.scale_
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                visible: root.iidbMode
                         ? iidbModel.count === 0
                         : root.recentMode
                         ? recentModel.count === 0
                         : (files.count === 0 && files.status === FolderListModel.Ready)
                textFormat: Text.PlainText
                text: root.iidbMode
                      ? (api.iidb.busy ? "Contacting iiDB…"
                         : api.iidb.status || "Search sends the title to iiDB.")
                      : root.recentMode ? "Nothing saved in those folders yet"
                      : "No images or folders here"
                font.family: T.font.ui
                font.pixelSize: T.size.body * root.scale_
                color: T.color.textDim
            }

            Keys.onPressed: function(event) {
                if (event.key === Qt.Key_Escape) {
                    event.accepted = true
                    root.cancelled()
                } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                    event.accepted = true
                    root.activate(grid.currentIndex)
                } else if (event.key === Qt.Key_Backspace) {
                    event.accepted = true
                    root.goUp()
                }
            }
        }

        // ── footer ───────────────────────────────────────────────────
        Item {
            id: foot
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            height: 56 * root.scale_

            Rectangle {
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: 1
                color: T.color.strokeSoft
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.leftMargin: 22 * root.scale_
                textFormat: Text.PlainText
                text: root.iidbMode
                      ? (api.iidb.busy ? "Contacting iiDB…" : api.iidb.status)
                      : root.recentMode
                      ? "Double-click or Enter to use  ·  Esc closes"
                      : "Double-click or Enter to use  ·  Backspace goes up  ·  Esc closes"
                font.family: T.font.ui
                font.pixelSize: 10 * root.scale_
                color: T.color.textDim
            }

            Row {
                anchors.verticalCenter: parent.verticalCenter
                anchors.right: parent.right
                anchors.rightMargin: 18 * root.scale_
                spacing: 8 * root.scale_

                // Reset lives here so it is a visible choice rather than
                // something you have to know to right-click for.
                Rectangle {
                    width: 162 * root.scale_
                    height: 34 * root.scale_
                    radius: T.metric.radius * root.scale_
                    color: autoMouse.containsMouse ? T.color.surfaceUp : "transparent"
                    border.width: 1
                    border.color: T.color.line
                    opacity: root.canReset ? 1 : 0.5
                    Text {
                        anchors.centerIn: parent
                        text: "Use default cover"
                        font.family: T.font.ui
                        font.pixelSize: T.size.small * root.scale_
                        color: T.color.textMid
                    }
                    MouseArea {
                        id: autoMouse
                        anchors.fill: parent
                        enabled: root.canReset
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.resetRequested()
                    }
                }

                Rectangle {
                    readonly property bool ready: grid.currentIndex >= 0
                        && grid.currentIndex < grid.count && (!root.iidbMode || !api.iidb.busy)
                    width: 128 * root.scale_
                    height: 34 * root.scale_
                    radius: T.metric.radius * root.scale_
                    color: useMouse.containsMouse ? T.color.accentDeep : T.color.accent
                    opacity: ready ? 1 : 0.5
                    Text {
                        anchors.centerIn: parent
                        text: root.currentIsDir ? "Open folder"
                            : root.iidbMode ? (api.iidb.selectingTitle ? "Show covers" : "Download and use")
                            : "Use this image"
                        font.family: T.font.ui
                        font.pixelSize: T.size.small * root.scale_
                        font.weight: Font.DemiBold
                        color: T.color.bgDeep
                    }
                    MouseArea {
                        id: useMouse
                        anchors.fill: parent
                        enabled: parent.ready
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.activate(grid.currentIndex)
                    }
                }
            }
        }
    }
}

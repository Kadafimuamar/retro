import QtQuick
import Qt5Compat.GraphicalEffects
import "../js/Theme.js" as T

// Full game page: background art, large cover, a Play button, the metadata
// Pegasus actually has, and screenshots. Rows with no data are not rendered
// at all — an empty "Developer —" line is worse than its absence.
FocusScope {
    id: root

    property real scale_: 1.0
    property var game: null
    property var covers: null          // CoverStore

    signal launchRequested(var game)
    signal closed()
    signal completionToggled(var game)

    property bool completed: false

    // Shown under the buttons after a cover is set or reset, so the
    // action reports itself rather than only changing a picture that
    // may be scrolled out of view.
    property string coverNote: ""

    function setCover(url) {
        if (!covers || !game)
            return
        if (covers.apply(game, url))
            coverNote = "Cover set."
    }

    function takeRemoteCover(index) {
        if (!game)
            return
        coverNote = "Fetching that cover from iiDB…"
        api.iidb.choose(game, index)
    }

    Connections {
        target: api.iidb
        function onChosen(game, path) {
            if (game !== root.game || !root.covers)
                return
            root.coverNote = "Cover set from iiDB."
        }
        function onFailed(reason) {
            root.coverNote = "iiDB: " + reason
        }
    }

    // "8h 30m", "90m", "2.5h", or a bare number meaning hours. The same
    // forms pegasus-library accepts, so what you type here and what you
    // would type on the command line are the same thing.
    function parseDuration(text) {
        var t = String(text || "").trim().toLowerCase()
        if (t === "")
            return 0
        const number = /^(\d+(?:\.\d+)?)$/.exec(t)
        const units = /^(?:(\d+(?:\.\d+)?)\s*h\s*)?(?:(\d+(?:\.\d+)?)\s*m)?$/.exec(t)
        if (!number && !units)
            return -1
        const seconds = Math.round(number ? Number(number[1]) * 3600
            : Number(units[1] || 0) * 3600 + Number(units[2] || 0) * 60)
        return seconds <= 2147483647 ? seconds : -1
    }

    // Type "8h 30m", "90m", "2.5h" or just a number of hours.
    Component {
        id: beatEditor
        Rectangle {
            width: 88 * root.scale_
            height: 24 * root.scale_
            radius: 6 * root.scale_
            color: T.color.glassSoft
            border.width: 1
            border.color: T.color.accent
            property bool finishing: false

            // parent is the Loader, which carries the cell.
            function finish(save) {
                if (finishing)
                    return
                finishing = true
                if (save && root.game) {
                    const value = root.parseDuration(field.text)
                    if (value >= 0)
                        root.game.timeToBeat = value
                }
                parent.cell.editing = false     // unloads this
            }

            TextInput {
                id: field
                anchors.fill: parent
                anchors.leftMargin: 7 * root.scale_
                anchors.rightMargin: 7 * root.scale_
                verticalAlignment: TextInput.AlignVCenter
                font.family: T.font.ui
                font.pixelSize: T.size.small * root.scale_
                color: T.color.text
                selectByMouse: true
                clip: true
                text: (root.game && root.game.timeToBeat > 0)
                      ? (root.game.timeToBeat / 3600).toFixed(1).replace(/\.0$/, "") + "h"
                      : ""
                Component.onCompleted: { forceActiveFocus(); selectAll() }
                onAccepted: parent.finish(true)
                Keys.onEscapePressed: parent.finish(false)
                onActiveFocusChanged: if (!activeFocus) parent.finish(true)
            }
        }
    }

    function resetCover() {
        if (!covers || !game)
            return
        if (!covers.hasOverride(game)) {
            coverNote = "This game is already using its default cover."
            return
        }
        if (covers.reset(game))
            coverNote = "Back to the default cover."
    }

    Connections {
        target: root.covers
        function onFailed(game, reason) {
            if (game === root.game)
                root.coverNote = "Could not change the cover: " + reason
        }
    }

    CoverPicker {
        id: coverDialog
        anchors.fill: parent
        scale_: root.scale_
        visible: false
        z: 40
        canReset: root.covers ? root.covers.hasOverride(root.game) : false

        onPicked: function(fileUrl) {
            visible = false
            root.setCover(fileUrl)
            root.forceActiveFocus()
        }
        onPickedRemote: function(index) {
            visible = false
            root.takeRemoteCover(index)
            root.forceActiveFocus()
        }
        onResetRequested: {
            visible = false
            root.resetCover()
            root.forceActiveFocus()
        }
        onCancelled: {
            api.iidb.clear()
            visible = false
            root.forceActiveFocus()
        }
    }

    readonly property real measure: 640 * scale_      // comfortable text width

    // The cover here follows the same measured shape as the grid tiles,
    // so a landscape SNES box is not stretched into a portrait frame.
    readonly property real coverRatio:
        (game && game.collection) ? game.collection.ratio : T.metric.coverRatio

    readonly property string systemName:
        (game && game.collection) ? game.collection.name : ""

    // One source of truth for the fact table, so the spacer above it can
    // know whether anything will render.
    readonly property var factRows: {
        if (!game)
            return []
        // Play time, last played and completion have their own row
        // under the Play button, so they are not repeated here.
        var all = [
            { "k": "Released",     "v": T.releaseDate(game) },
            { "k": "Console",      "v": root.systemName },
            { "k": "Version",      "v": game.version || "" },
            { "k": "Developer",    "v": game.developer || "" },
            { "k": "Publisher",    "v": game.publisher || "" },
            { "k": "Genre",        "v": game.genre || "" },
            { "k": "Players",      "v": game.players > 1 ? String(game.players) : "" },
            { "k": "Times played", "v": game.playCount > 0 ? String(game.playCount) : "" }
        ]
        var out = []
        for (var i = 0; i < all.length; i++)
            if (String(all[i].v).length > 0)
                out.push(all[i])
        return out
    }

    // Play time, last played and where you are with it. Always three
    // entries: "never played" is a fact worth stating plainly, and a row
    // that comes and goes makes the block jump about as you browse.
    readonly property var playRows: {
        if (!game)
            return []
        var status = root.completed ? "Completed"
                   : (game.playCount > 0 ? "Playing" : "Not played")
        // Time to beat sits next to your own play time on purpose:
        // the pair is the interesting part. "25 min" means one thing
        // beside a two-hour game and another beside a sixty-hour one.
        return [
            { "k": "PLAY TIME",   "v": T.playTime(game.playTime) || "—",
              "accent": false },
            { "k": "TIME TO BEAT", "v": game.timeToBeat > 0
                                        ? T.playTime(game.timeToBeat) : "—",
              "accent": false, "edit": true },
            { "k": "LAST PLAYED", "v": T.lastPlayed(game.lastPlayed) || "Never",
              "accent": false },
            { "k": "STATUS",      "v": status, "accent": root.completed }
        ]
    }

    // The media strip, exactly as the library wrote it: the title screen
    // first, then the game being played, five at most.
    //
    // The extras — screenshot, titlescreen, background — used to be
    // folded in on top of screenshotList. They are all drawn from the
    // same handful of files, so that only ever appended something the
    // library had already considered and ordered, and it is what put a
    // sixth thumbnail on the page. Duplicates are still filtered, since
    // Pegasus will happily hand back the same path twice.
    readonly property var shots: {
        if (!game || !game.assets)
            return []
        var out = []
        var list = game.assets.screenshots || []
        for (var i = 0; i < list.length; i++) {
            var u = list[i]
            if (!u)
                continue
            var seen = false
            for (var j = 0; j < out.length; j++)
                if (out[j] === u) { seen = true; break }
            if (!seen)
                out.push(u)
        }
        return out
    }

    // ── the two covers ───────────────────────────────────────────────
    // The page shows the cover in use and, beside it, the photograph of
    // the real box it was made from.

    function _asset(name) {
        return (game && game.assets) ? String(game.assets[name] || "") : ""
    }

    // Empty when there is no scan, or when the scan IS the cover on
    // show — printing the same picture twice says nothing.
    readonly property string boxArtUrl: {
        var box = _asset("boxArt") || (game && game.legacyScan) || ""
        if (box === "")
            return ""
        var shown = (covers ? covers.urlFor(game) : "")
        if (shown === "" && game && game.assets)
            shown = String(game.assets.boxFront || "")
        if (shown.split("?")[0] === box)
            return ""
        return box
    }

    // Name the left cover for what it actually is, so a hand-set one is
    // not quietly passed off as iiDB's work.
    readonly property string coverLabel: {
        var shown = covers ? covers.urlFor(game) : ""
        if (shown === "" && game && game.assets)
            shown = String(game.assets.boxFront || "")
        if ((covers && covers.hasOverride(game)) || shown.indexOf("custom.png") !== -1)
            return "YOUR COVER"
        if (shown.indexOf("iisuBoxart.png") !== -1)
            return "iiSU COVER"
        return "COVER"
    }

    property int lightboxIndex: -1
    property string lightboxUrl: ""
    readonly property bool lightboxOpen: lightboxIndex >= 0 || lightboxUrl !== ""

    function openLightbox(i) {
        if (i >= 0 && i < shots.length) {
            lightboxUrl = ""
            lightboxIndex = i
        }
    }
    // The box art is not in the screenshot strip, so it goes to the
    // lightbox by URL rather than by index.
    function openBoxLightbox() {
        if (boxArtUrl !== "") {
            lightboxIndex = -1
            lightboxUrl = boxArtUrl
        }
    }
    function closeLightbox() { lightboxIndex = -1; lightboxUrl = "" }
    function stepLightbox(d) {
        if (!lightboxOpen || shots.length === 0) return
        lightboxIndex = (lightboxIndex + d + shots.length) % shots.length
    }

    // Prefer the short summary. LaunchBox overviews run to several
    // paragraphs of marketing copy, which buries everything else on the
    // page; the long text stays in the metadata for anyone who wants it.
    readonly property string descText: {
        if (!game)
            return ""
        return game.summary || game.description || ""
    }

    Rectangle {
        anchors.fill: parent
        color: T.color.bg
    }

    // The game page sits on the same charcoal as everywhere else. The
    // artwork lives in the cover and the media strip below, not behind
    // the text — which keeps contrast identical on every game.
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#1d2126" }
            GradientStop { position: 0.6; color: T.color.ground }
            GradientStop { position: 1.0; color: "#17191d" }
        }
    }

    // ── top bar ──────────────────────────────────────────────────────
    Item {
        id: topbar
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: T.metric.topbarHeight * root.scale_

        MouseArea {
            id: backMouse
            anchors.left: parent.left
            anchors.leftMargin: (T.metric.pad + 2) * root.scale_
            anchors.verticalCenter: parent.verticalCenter
            width: backRow.width + 16 * root.scale_
            height: 34 * root.scale_
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.closed()

            Row {
                id: backRow
                anchors.centerIn: parent
                spacing: 8 * root.scale_
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "←"
                    font.family: T.font.ui
                    font.pixelSize: T.size.large * root.scale_
                    color: backMouse.containsMouse ? T.color.text : T.color.textMid
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Back"
                    font.family: T.font.ui
                    font.pixelSize: T.size.body * root.scale_
                    color: backMouse.containsMouse ? T.color.text : T.color.textMid
                }
            }
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
            anchors.rightMargin: T.metric.pad * root.scale_
            textFormat: Text.PlainText
            text: root.systemName
            font.family: T.font.ui
            font.pixelSize: T.size.micro * root.scale_
            font.letterSpacing: 1.2 * root.scale_
            color: T.color.textDim
        }
    }

    // ── scrollable body ──────────────────────────────────────────────
    Flickable {
        id: flick
        anchors.top: topbar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        contentHeight: body.height + 56 * root.scale_
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        flickDeceleration: 4000

        Column {
            id: body
            x: (T.metric.pad + 6) * root.scale_
            width: flick.width - 2 * x
            spacing: 36 * root.scale_

            // ── cover + info, side by side ───────────────────────────
            Item {
                width: body.width
                height: Math.max(cover.height, info.height)

                Item {
                    id: cover
                    // Hold the cover's AREA steady whatever its shape, so
                    // a wide box and a tall case occupy the page equally.
                    readonly property int artWidth: Math.min(Math.round(Math.sqrt(
                               Math.pow(300 * root.scale_, 2) * 1.4
                               / Math.max(0.55, root.coverRatio))),
                           body.width * 0.34)
                    readonly property int artHeight: Math.round(artWidth * root.coverRatio)

                    // The framed cover, and beside it the box itself.
                    width: artWidth + (boxShot.visible
                           ? boxShot.width + 18 * root.scale_ : 0)
                    height: artHeight + caption.height + 7 * root.scale_

                    // Shadow grounds the cover against the blurred art.
                    RectangularGlow {
                        anchors.fill: coverArt
                        glowRadius: 18 * root.scale_
                        spread: 0.1
                        color: T.color.shadow
                        opacity: 0.6
                        cornerRadius: T.metric.cardRadius * root.scale_ + glowRadius
                    }

                    Poster {
                        id: coverArt
                        anchors.top: parent.top
                        anchors.left: parent.left
                        width: cover.artWidth
                        height: cover.artHeight
                        game: root.game
                        scale_: root.scale_
                        covers: root.covers
                    }

                    Text {
                        id: caption
                        anchors.top: coverArt.bottom
                        anchors.topMargin: 7 * root.scale_
                        anchors.left: coverArt.left
                        width: coverArt.width
                        horizontalAlignment: Text.AlignHCenter
                        text: root.coverLabel
                        font.family: T.font.ui
                        font.pixelSize: 9 * root.scale_
                        font.letterSpacing: 0.8 * root.scale_
                        color: T.color.textDim
                        elide: Text.ElideRight
                    }

                    // ── the original box ─────────────────────────────
                    // The photograph of the real thing, next to the
                    // framed cover made from it. Hidden when the two
                    // would be the same picture.
                    Item {
                        id: boxShot
                        anchors.top: parent.top
                        anchors.left: coverArt.right
                        anchors.leftMargin: 18 * root.scale_
                        // Box scans are portrait; match the cover's
                        // height and let the width follow the image.
                        height: cover.artHeight
                        width: Math.round(cover.artWidth * 0.78)
                        visible: root.boxArtUrl !== ""

                        Rectangle {
                            anchors.fill: parent
                            radius: T.metric.cardRadius * root.scale_
                            color: T.color.glassSoft
                            border.width: 1
                            border.color: T.color.lineSoft
                        }

                        Image {
                            id: boxImage
                            anchors.fill: parent
                            anchors.margins: 6 * root.scale_
                            source: root.boxArtUrl
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                            smooth: true
                            mipmap: true
                            sourceSize.width: Math.round(parent.width * 2)
                        }

                        Text {
                            anchors.top: parent.bottom
                            anchors.topMargin: 7 * root.scale_
                            width: parent.width
                            horizontalAlignment: Text.AlignHCenter
                            text: "ORIGINAL BOX"
                            font.family: T.font.ui
                            font.pixelSize: 9 * root.scale_
                            font.letterSpacing: 0.8 * root.scale_
                            color: T.color.textDim
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.openBoxLightbox()
                        }
                    }
                }

                Column {
                    id: info
                    anchors.left: cover.right
                    anchors.leftMargin: 32 * root.scale_
                    anchors.top: parent.top
                    width: body.width - cover.width - 32 * root.scale_
                    spacing: 0

                    // Wordmark as the page's masthead, with the title in
                    // type when the game has no logo.
                    //
                    // The Image sits inside a box rather than being sized
                    // directly: setting only sourceSize.height leaves
                    // sourceSize.width reading back as 0, so the old width
                    // binding fell through to the full column width and
                    // PreserveAspectFit centred the logo — which is why a
                    // wordmark that belongs beside the cover was sitting
                    // on its own in the middle of the page. implicitWidth
                    // and implicitHeight are the decoded size and always
                    // carry the right ratio.
                    Item {
                        id: heroLogo
                        readonly property bool ready: logoImage.status === Image.Ready
                        readonly property real ratio:
                            (logoImage.implicitWidth > 0 && logoImage.implicitHeight > 0)
                            ? logoImage.implicitWidth / logoImage.implicitHeight : 3.0
                        visible: ready
                        width: parent.width
                        height: ready ? Math.min(138 * root.scale_,
                                                 parent.width / Math.max(0.2, ratio)) : 0

                        Image {
                            id: logoImage
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            height: parent.height
                            width: Math.min(parent.width, height * heroLogo.ratio)
                            source: (root.game && root.game.assets)
                                    ? (root.game.assets.logo || "") : ""
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                            smooth: true
                            mipmap: true
                            sourceSize.height: 420
                        }
                    }

                    Text {
                        width: parent.width
                        visible: !heroLogo.visible
                        textFormat: Text.PlainText
                        text: root.game ? root.game.title : ""
                        font.family: T.font.ui
                        font.pixelSize: T.size.display * root.scale_
                        font.weight: Font.Bold
                        font.letterSpacing: -1.0 * root.scale_
                        color: T.color.text
                        wrapMode: Text.WordWrap
                        lineHeight: 1.08
                    }

                    // The title in small type under a wordmark, because a
                    // logo is artwork first and does not always spell the
                    // name the library sorts and searches by.
                    Text {
                        width: parent.width
                        visible: heroLogo.visible
                        topPadding: 6 * root.scale_
                        textFormat: Text.PlainText
                        text: root.game ? root.game.title : ""
                        font.family: T.font.ui
                        font.pixelSize: T.size.large * root.scale_
                        font.weight: Font.DemiBold
                        color: T.color.textMid
                        elide: Text.ElideRight
                    }

                    Item { width: 1; height: 22 * root.scale_ }

                    // ── actions ──────────────────────────────────────
                    Row {
                        spacing: 10 * root.scale_

                        Rectangle {
                            width: 150 * root.scale_
                            height: 42 * root.scale_
                            radius: T.metric.radius * root.scale_
                            color: playMouse.pressed ? T.color.accentDeep
                                 : playMouse.containsMouse ? Qt.lighter(T.color.accent, 1.08)
                                 : T.color.accent
                            Behavior on color {
                                ColorAnimation { duration: T.anim.fast }
                            }

                            // Focus ring, so controller/keyboard users can
                            // see that Enter will launch.
                            Rectangle {
                                anchors.fill: parent
                                anchors.margins: -3 * root.scale_
                                radius: (T.metric.radius + 3) * root.scale_
                                color: "transparent"
                                border.width: 2 * root.scale_
                                border.color: T.color.accent
                                opacity: root.activeFocus ? 0.55 : 0
                                Behavior on opacity {
                                    NumberAnimation { duration: T.anim.fast }
                                }
                            }

                            Row {
                                anchors.centerIn: parent
                                spacing: 9 * root.scale_
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "▶"
                                    font.pixelSize: T.size.body * root.scale_
                                    color: T.color.bgDeep
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "Play"
                                    font.family: T.font.ui
                                    font.pixelSize: T.size.medium * root.scale_
                                    font.weight: Font.DemiBold
                                    color: T.color.bgDeep
                                }
                            }

                            MouseArea {
                                id: playMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.launchRequested(root.game)
                            }
                        }

                        Rectangle {
                            width: 148 * root.scale_
                            height: 42 * root.scale_
                            radius: T.metric.radius * root.scale_
                            color: doneMouse.containsMouse ? T.color.surfaceUp : T.color.surface
                            border.width: 1
                            border.color: root.completed ? T.color.good : T.color.line
                            Behavior on border.color { ColorAnimation { duration: T.anim.fast } }

                            Row {
                                anchors.centerIn: parent
                                spacing: 8 * root.scale_
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: root.completed ? "✓" : "○"
                                    font.pixelSize: T.size.medium * root.scale_
                                    color: root.completed ? T.color.good : T.color.textMid
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: root.completed ? "Completed" : "Mark complete"
                                    font.family: T.font.ui
                                    font.pixelSize: T.size.body * root.scale_
                                    color: T.color.textMid
                                }
                            }
                            MouseArea {
                                id: doneMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.completionToggled(root.game)
                            }
                        }

                        Rectangle {
                            width: 136 * root.scale_
                            height: 42 * root.scale_
                            radius: T.metric.radius * root.scale_
                            color: favMouse.containsMouse ? T.color.surfaceUp : T.color.surface
                            border.width: 1
                            border.color: T.color.line
                            Behavior on color {
                                ColorAnimation { duration: T.anim.fast }
                            }

                            Row {
                                anchors.centerIn: parent
                                spacing: 8 * root.scale_
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: (root.game && root.game.favorite) ? "★" : "☆"
                                    font.pixelSize: T.size.medium * root.scale_
                                    color: (root.game && root.game.favorite) ? T.color.gold : T.color.textMid
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: (root.game && root.game.favorite) ? "Favourite" : "Add favourite"
                                    font.family: T.font.ui
                                    font.pixelSize: T.size.body * root.scale_
                                    color: T.color.textMid
                                }
                            }

                            MouseArea {
                                id: favMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: if (root.game) root.game.favorite = !root.game.favorite
                            }
                        }

                        // ── cover ────────────────────────────────────
                        // Hidden for a game whose art folder we were not
                        // told about: an older metadata file predates
                        // x-artdir, and there would be nowhere to write.
                        Rectangle {
                            visible: root.covers && root.covers.canEdit(root.game)
                            width: 132 * root.scale_
                            height: 42 * root.scale_
                            radius: T.metric.radius * root.scale_
                            color: coverMouse.containsMouse ? T.color.surfaceUp : T.color.surface
                            border.width: 1
                            border.color: T.color.line
                            Behavior on color { ColorAnimation { duration: T.anim.fast } }

                            Row {
                                anchors.centerIn: parent
                                spacing: 8 * root.scale_
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "\u25A3"
                                    font.pixelSize: T.size.medium * root.scale_
                                    color: T.color.textMid
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "Change cover"
                                    font.family: T.font.ui
                                    font.pixelSize: T.size.body * root.scale_
                                    color: T.color.textMid
                                }
                            }

                            MouseArea {
                                id: coverMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                acceptedButtons: Qt.LeftButton | Qt.RightButton
                                onClicked: {
                                    if (mouse.button === Qt.RightButton)
                                        root.resetCover()
                                    else
                                        coverDialog.open(root.game)
                                }
                            }
                        }
                    }

                    // ── how much you have played it ──────────────────
                    // Pegasus counts play time and sessions itself; the
                    // completion flag is the theme's, since nothing in
                    // the library knows whether you finished a game.
                    Item { width: 1; height: 16 * root.scale_ }

                    Row {
                        spacing: 28 * root.scale_

                        Repeater {
                            model: root.playRows
                            delegate: Column {
                                id: statCell
                                spacing: 3 * root.scale_
                                property bool editing: false
                                // Nothing fills this in for you yet, so
                                // the one figure you can know yourself is
                                // typed here rather than only on the
                                // command line.
                                readonly property bool editable:
                                    modelData.edit === true

                                Text {
                                    text: modelData.k
                                    font.family: T.font.ui
                                    font.pixelSize: 9 * root.scale_
                                    font.letterSpacing: 0.9 * root.scale_
                                    color: T.color.textDim
                                }

                                Item {
                                    width: Math.max(statValue.implicitWidth,
                                                    statCell.editable ? 88 * root.scale_ : 0)
                                    height: statValue.implicitHeight

                                    Text {
                                        id: statValue
                                        visible: !statCell.editing
                                        textFormat: Text.PlainText
                                        text: modelData.v
                                        font.family: T.font.ui
                                        font.pixelSize: T.size.medium * root.scale_
                                        font.weight: Font.DemiBold
                                        color: modelData.accent ? T.color.good
                                             : (statCell.editable && statHover.hovered)
                                               ? T.color.accent : T.color.text
                                    }

                                    HoverHandler {
                                        id: statHover
                                        enabled: statCell.editable && !statCell.editing
                                        cursorShape: Qt.PointingHandCursor
                                    }
                                    TapHandler {
                                        enabled: statCell.editable && !statCell.editing
                                        onTapped: statCell.editing = true
                                    }

                                    // Built only for the cell that can
                                    // be edited. One TextInput on the
                                    // page, not one per statistic with
                                    // three of them inert.
                                    Loader {
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.left: parent.left
                                        active: statCell.editable && statCell.editing
                                        sourceComponent: beatEditor
                                        // Handed to the editor outright
                                        // rather than reached by walking
                                        // three parents up and hoping the
                                        // layout never changes.
                                        property var cell: statCell
                                    }
                                }
                            }
                        }
                    }

                    // Outcome of the last cover change, and the hint that
                    // right-click is how you undo one.
                    Text {
                        visible: text !== ""
                        width: root.measure
                        topPadding: 10 * root.scale_
                        textFormat: Text.PlainText
                        text: root.coverNote
                        wrapMode: Text.WordWrap
                        font.family: T.font.ui
                        font.pixelSize: T.size.micro * root.scale_
                        color: T.color.textDim
                    }

                    Item {
                        width: 1
                        height: 24 * root.scale_
                        visible: aboutPanel.visible
                    }

                    // ── about ────────────────────────────────────────
                    // Description and facts in one card rather than two
                    // stacks of loose text. They answer the same question
                    // — what is this game — and reading them as one block
                    // is the whole reason to group them.
                    Rectangle {
                        id: aboutPanel
                        // The card uses the width the column has; the
                        // prose inside does not, because a 110-character
                        // line is not easier to read for being wider.
                        width: Math.min(parent.width, 980 * root.scale_)
                        height: aboutCol.implicitHeight + 2 * aboutCol.pad
                        visible: root.descText !== "" || root.factRows.length > 0
                        radius: T.metric.panelRadius * root.scale_
                        color: T.color.glassSoft
                        border.width: 1
                        border.color: T.color.lineSoft

                        Column {
                            id: aboutCol
                            readonly property real pad: 20 * root.scale_
                            x: pad
                            y: pad
                            width: parent.width - 2 * pad
                            spacing: 0

                            Text {
                                width: Math.min(parent.width, root.measure)
                                visible: root.descText !== ""
                                textFormat: Text.PlainText
                                text: root.descText
                                font.family: T.font.ui
                                font.pixelSize: T.size.body * root.scale_
                                color: T.color.textMid
                                wrapMode: Text.WordWrap
                                lineHeight: 1.5
                            }

                            Item {
                                width: 1
                                height: 16 * root.scale_
                                visible: root.descText !== "" && root.factRows.length > 0
                            }

                            // Two columns where there is room: a single
                            // tall list of six short facts wastes the
                            // width this panel has and the eye has to
                            // travel further than the content deserves.
                            Grid {
                                width: parent.width
                                columns: parent.width > 460 * root.scale_ ? 2 : 1
                                columnSpacing: 26 * root.scale_
                                rowSpacing: 0

                                Repeater {
                                    model: root.factRows

                                    delegate: Item {
                                        width: (aboutCol.width
                                                - (parent.columns - 1) * 26 * root.scale_)
                                               / parent.columns
                                        height: 32 * root.scale_

                                        Rectangle {
                                            anchors.top: parent.top
                                            width: parent.width
                                            height: 1
                                            color: T.color.lineSoft
                                        }

                                        Text {
                                            anchors.left: parent.left
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: 96 * root.scale_
                                            text: modelData.k
                                            font.family: T.font.ui
                                            font.pixelSize: T.size.micro * root.scale_
                                            font.letterSpacing: 0.8 * root.scale_
                                            color: T.color.textDim
                                            elide: Text.ElideRight
                                        }
                                        Text {
                                            anchors.left: parent.left
                                            anchors.leftMargin: 104 * root.scale_
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            textFormat: Text.PlainText
                                            text: modelData.v
                                            font.family: T.font.ui
                                            font.pixelSize: T.size.body * root.scale_
                                            color: T.color.text
                                            elide: Text.ElideRight
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ── media strip ──────────────────────────────────────────
            // Every image Pegasus has for this game, in one scrollable
            // row. Click any of them to see it full size.
            Column {
                width: body.width
                spacing: 12 * root.scale_
                visible: root.shots.length > 0

                Row {
                    spacing: 10 * root.scale_
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: "MEDIA"
                        font.family: T.font.ui
                        font.pixelSize: T.size.micro * root.scale_
                        font.weight: Font.Bold
                        font.letterSpacing: 1.4 * root.scale_
                        color: T.color.textDim
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: T.plural(root.shots.length, "image", "images")
                        font.family: T.font.ui
                        font.features: T.tabular
                        font.pixelSize: T.size.micro * root.scale_
                        color: T.color.textDim
                        opacity: 0.7
                    }
                }

                Flickable {
                    width: body.width
                    height: shotRow.height
                    contentWidth: shotRow.width
                    contentHeight: shotRow.height
                    clip: true
                    flickableDirection: Flickable.HorizontalFlick
                    boundsBehavior: Flickable.StopAtBounds

                    Row {
                        id: shotRow
                        spacing: 12 * root.scale_

                        Repeater {
                            model: root.shots

                            delegate: Rectangle {
                                width: 300 * root.scale_
                                height: Math.round(width * 0.75)
                                radius: T.metric.cardRadius * root.scale_
                                color: T.color.glass
                                clip: true
                                border.width: 1
                                border.color: shotMouse.containsMouse
                                              ? T.color.accent : T.color.stroke
                                Behavior on border.color {
                                    ColorAnimation { duration: T.anim.fast }
                                }

                                Image {
                                    anchors.fill: parent
                                    anchors.margins: 1
                                    source: modelData
                                    fillMode: Image.PreserveAspectFit
                                    asynchronous: true
                                    // Retro screenshots are tiny; keep the
                                    // pixels crisp rather than smearing them.
                                    smooth: sourceSize.width > 400
                                    sourceSize.width: 800
                                }

                                Rectangle {
                                    anchors.fill: parent
                                    radius: parent.radius
                                    color: T.color.groundDeep
                                    opacity: shotMouse.containsMouse ? 0.25 : 0
                                    Behavior on opacity {
                                        NumberAnimation { duration: T.anim.fast }
                                    }
                                }

                                MouseArea {
                                    id: shotMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.openLightbox(index)
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // ── keys ─────────────────────────────────────────────────────────
    Keys.onPressed: function(event) {
        if (api.keys.isCancel(event) && !event.isAutoRepeat) {
            event.accepted = true
            if (root.lightboxOpen)
                root.closeLightbox()
            else
                root.closed()
            return
        }
        if (root.lightboxOpen) {
            if (event.key === Qt.Key_Left)  { event.accepted = true; root.stepLightbox(-1); return }
            if (event.key === Qt.Key_Right) { event.accepted = true; root.stepLightbox(1);  return }
        }
        if (api.keys.isAccept(event) && !event.isAutoRepeat) {
            event.accepted = true
            root.launchRequested(root.game)
            return
        }
        if (api.keys.isFilters(event) && !event.isAutoRepeat) {
            event.accepted = true
            if (root.game)
                root.game.favorite = !root.game.favorite
            return
        }
        if (event.key === Qt.Key_Down) {
            event.accepted = true
            flick.contentY = Math.min(Math.max(0, flick.contentHeight - flick.height),
                                      flick.contentY + 80 * root.scale_)
            return
        }
        if (event.key === Qt.Key_Up) {
            event.accepted = true
            flick.contentY = Math.max(0, flick.contentY - 80 * root.scale_)
            return
        }
    }

    // Reset scroll whenever a different game is shown. The cover note
    // goes too: it was about the game you were looking at.
    onGameChanged: {
        flick.contentY = 0
        lightboxIndex = -1
        lightboxUrl = ""
        coverNote = ""
    }

    // ── screenshot viewer ────────────────────────────────────────────
    // A window on the page rather than a takeover of it: the shot is
    // shown large with the page still visible around it, which keeps
    // the sense of where you are. Retro screenshots are tiny, so they
    // are scaled with smoothing off to stay crisp rather than blurred
    // up to fill the space.
    Rectangle {
        id: lightbox
        anchors.fill: parent
        color: "#C00B0D11"
        visible: root.lightboxOpen
        z: 50

        // Clicking the dimmed page behind the window closes it.
        MouseArea {
            anchors.fill: parent
            onClicked: root.closeLightbox()
            cursorShape: Qt.ArrowCursor
        }

        Rectangle {
            id: viewer
            anchors.centerIn: parent
            width: Math.min(parent.width * 0.72, 1180 * root.scale_)
            height: Math.min(parent.height * 0.78, 820 * root.scale_)
            radius: T.metric.panelRadius * root.scale_
            color: T.color.surface
            border.width: 1
            border.color: T.color.stroke

            // Swallow clicks inside the window so it does not close.
            MouseArea { anchors.fill: parent }

            Item {
                id: stage
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: viewerFoot.top
                anchors.margins: 18 * root.scale_

                Image {
                    id: viewerImage
                    anchors.centerIn: parent
                    source: root.lightboxUrl !== "" ? root.lightboxUrl
                          : root.lightboxIndex >= 0 ? root.shots[root.lightboxIndex] : ""
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                    smooth: false
                    mipmap: false
                    // Fit inside the stage without ever enlarging past
                    // the stage itself; a 256x224 shot still fills it.
                    width: (sourceSize.width && sourceSize.height)
                           ? Math.min(parent.width,
                                      parent.height * sourceSize.width / sourceSize.height)
                           : parent.width
                    height: (sourceSize.width && sourceSize.height)
                            ? Math.min(parent.height,
                                       parent.width * sourceSize.height / sourceSize.width)
                            : parent.height

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: root.lightboxUrl !== "" ? Qt.ArrowCursor
                                                             : Qt.PointingHandCursor
                        onClicked: root.lightboxUrl !== "" ? root.closeLightbox()
                                                           : root.stepLightbox(1)
                    }
                }
            }

            // ── arrows, one each side of the picture ─────────────────
            Repeater {
                model: (root.shots.length > 1 && root.lightboxUrl === "") ? [-1, 1] : []
                delegate: Rectangle {
                    width: 42 * root.scale_
                    height: width
                    radius: width / 2
                    anchors.verticalCenter: stage.verticalCenter
                    anchors.left: modelData === -1 ? viewer.left : undefined
                    anchors.right: modelData === 1 ? viewer.right : undefined
                    anchors.leftMargin: 14 * root.scale_
                    anchors.rightMargin: 14 * root.scale_
                    color: arrowMouse.containsMouse ? T.color.surfacePress
                                                    : T.color.surfaceUp
                    border.width: 1
                    border.color: T.color.line
                    Behavior on color { ColorAnimation { duration: T.anim.fast } }

                    Text {
                        anchors.centerIn: parent
                        text: modelData === -1 ? "‹" : "›"
                        font.family: T.font.ui
                        font.pixelSize: T.size.title * root.scale_
                        color: T.color.text
                    }
                    MouseArea {
                        id: arrowMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.stepLightbox(modelData)
                    }
                }
            }

            // ── footer: where you are, and how to get out ────────────
            Item {
                id: viewerFoot
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                height: 48 * root.scale_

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
                    anchors.leftMargin: 20 * root.scale_
                    text: root.lightboxUrl !== "" ? "Original box"
                          : root.lightboxIndex >= 0
                            ? (root.lightboxIndex + 1) + " / " + root.shots.length : ""
                    font.family: T.font.ui
                    font.pixelSize: T.size.body * root.scale_
                    color: T.color.text
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.right: closeViewer.left
                    anchors.rightMargin: 14 * root.scale_
                    visible: root.shots.length > 1 && root.lightboxUrl === ""
                    text: "Arrow keys to move"
                    font.family: T.font.ui
                    font.pixelSize: 9 * root.scale_
                    color: T.color.textDim
                }

                Rectangle {
                    id: closeViewer
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.right: parent.right
                    anchors.rightMargin: 16 * root.scale_
                    width: 92 * root.scale_
                    height: 30 * root.scale_
                    radius: T.metric.radius * root.scale_
                    color: closeViewerMouse.containsMouse ? T.color.surfaceUp
                                                          : "transparent"
                    border.width: 1
                    border.color: T.color.line
                    Text {
                        anchors.centerIn: parent
                        text: "Close  Esc"
                        font.family: T.font.ui
                        font.pixelSize: T.size.small * root.scale_
                        color: T.color.textMid
                    }
                    MouseArea {
                        id: closeViewerMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.closeLightbox()
                    }
                }
            }
        }
    }

    ScrollHint {
        flick: flick
        scale_: root.scale_
        inset: 6
    }
}

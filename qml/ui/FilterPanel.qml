import QtQuick
import "../js/Theme.js" as T
import "../js/Filters.js" as F

// Filter sheet. Every facet is multi-select and ORs within itself;
// different facets AND together, so "Platform or Shooter, from the 90s,
// favourites only" is one query.
//
// Options are built from the games actually present — a genre you own
// nothing in never appears, and the counts are live.
FocusScope {
    id: root

    property real scale_: 1.0
    property var genres: []
    property var decades: []
    property var franchises: []
    property bool favouritesOnly: false
    property string completion: ""          // "", unplayed, playing, completed

    readonly property int activeCount:
        genres.length + decades.length + franchises.length
        + (favouritesOnly ? 1 : 0) + (completion !== "" ? 1 : 0)

    signal closed()
    signal changed()

    // ── option lists, counted from the current source ────────────────
    property var genreOpts: []
    property var decadeOpts: []
    property var franchiseOpts: []

    // The model counts its own vocabulary; recomputing it here over
    // every game on every change was the same work done twice.
    property var source: null
    function tally() {
        if (!source) return
        genreOpts     = source.genreOptions()
        decadeOpts    = source.decadeOptions()
        franchiseOpts = source.franchiseOptions()
    }

    onSourceChanged: tally()

    function focusOption(step) {
        const options = []
        function visit(item) {
            if (!item.visible)
                return
            if (item.filterOption === true)
                options.push(item)
            else
                for (const child of item.children)
                    visit(child)
        }
        visit(body)
        if (!options.length)
            return
        const current = options.findIndex(option => option.activeFocus)
        const index = current < 0 ? (step < 0 ? options.length - 1 : 0)
                                 : Math.max(0, Math.min(options.length - 1, current + step))
        const option = options[index]
        option.forceActiveFocus()
        const y = option.mapToItem(body, 0, 0).y
        if (y < list.contentY)
            list.contentY = y
        else if (y + option.height > list.contentY + list.height)
            list.contentY = Math.min(y + option.height - list.height,
                                     Math.max(0, list.contentHeight - list.height))
    }

    function toggle(listName, value) {
        var cur = root[listName].slice()
        var i = cur.indexOf(value)
        if (i === -1) cur.push(value); else cur.splice(i, 1)
        root[listName] = cur
        root.changed()
    }

    function clearAll() {
        genres = []; decades = []; franchises = []
        favouritesOnly = false; completion = ""
        root.changed()
    }

    // ── sheet ────────────────────────────────────────────────────────
    Rectangle {
        anchors.fill: parent
        color: T.color.surface
        border.width: 1
        border.color: T.color.stroke
        radius: T.metric.panelRadius * root.scale_
    }

    // header
    Item {
        id: header
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: T.metric.pad * root.scale_
        height: 30 * root.scale_

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "FILTERS"
            font.family: T.font.ui
            font.pixelSize: T.size.micro * root.scale_
            font.weight: Font.Bold
            font.letterSpacing: 1.6 * root.scale_
            color: T.color.textDim
        }

        Row {
            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
            spacing: 10 * root.scale_

            Text {
                anchors.verticalCenter: parent.verticalCenter
                visible: root.activeCount > 0
                text: "Clear all"
                font.family: T.font.ui
                font.pixelSize: T.size.small * root.scale_
                color: clearMouse.containsMouse ? T.color.text : T.color.accent
                MouseArea {
                    id: clearMouse
                    anchors.fill: parent
                    anchors.margins: -6 * root.scale_
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.clearAll()
                }
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "✕"
                font.family: T.font.ui
                font.pixelSize: T.size.medium * root.scale_
                color: closeMouse.containsMouse ? T.color.text : T.color.textDim
                MouseArea {
                    id: closeMouse
                    anchors.fill: parent
                    anchors.margins: -8 * root.scale_
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.closed()
                }
            }
        }
    }

    // ── a reusable chip ──────────────────────────────────────────────
    Component {
        id: chip
        Rectangle {
            readonly property bool filterOption: true
            property string label: ""
            property int count: 0
            property bool on: false
            signal picked()

            width: chipRow.width + 20 * root.scale_
            height: 28 * root.scale_
            radius: 14 * root.scale_
            color: on ? T.color.accent
                 : chipMouse.containsMouse ? T.color.surfaceUp : T.color.glassSoft
            border.width: 1
            border.color: activeFocus ? T.color.text : on ? T.color.accent : T.color.stroke
            Behavior on color { ColorAnimation { duration: T.anim.fast } }
            Keys.onPressed: function(event) {
                if (api.keys.isAccept(event) && !event.isAutoRepeat) {
                    event.accepted = true
                    picked()
                }
            }

            Row {
                id: chipRow
                anchors.centerIn: parent
                spacing: 6 * root.scale_
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.PlainText
                    text: label
                    font.family: T.font.ui
                    font.pixelSize: T.size.small * root.scale_
                    font.weight: on ? Font.DemiBold : Font.Normal
                    color: on ? T.color.bgDeep : T.color.textMid
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    visible: count > 0
                    text: count
                    font.family: T.font.ui
                    font.features: T.tabular
                    font.pixelSize: 9 * root.scale_
                    color: on ? T.color.bgDeep : T.color.textDim
                    opacity: on ? 0.7 : 1
                }
            }
            MouseArea {
                id: chipMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: picked()
            }
        }
    }

    // ── body ─────────────────────────────────────────────────────────
    Flickable {
        id: list
        anchors.top: header.bottom
        anchors.topMargin: 8 * root.scale_
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: T.metric.pad * root.scale_
        anchors.rightMargin: T.metric.pad * root.scale_
        anchors.bottomMargin: T.metric.pad * root.scale_
        contentHeight: body.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: body
            width: parent.width
            spacing: 16 * root.scale_

            // favourites + completion
            Column {
                width: parent.width
                spacing: 7 * root.scale_
                Text {
                    text: "SHOW"
                    font.family: T.font.ui
                    font.pixelSize: 10 * root.scale_
                    font.weight: Font.Bold
                    font.letterSpacing: 1.2 * root.scale_
                    color: T.color.textDim
                }
                Flow {
                    width: parent.width
                    spacing: 6 * root.scale_
                    Loader {
                        sourceComponent: chip
                        onLoaded: {
                            item.label = "★ Favourites"
                            item.on = Qt.binding(function () { return root.favouritesOnly })
                            item.picked.connect(function () {
                                root.favouritesOnly = !root.favouritesOnly
                                root.changed()
                            })
                        }
                    }
                    Repeater {
                        model: F.COMPLETION_ORDER
                        Loader {
                            sourceComponent: chip
                            onLoaded: {
                                item.label = F.COMPLETION_LABELS[modelData]
                                item.on = Qt.binding(function () { return root.completion === modelData })
                                item.picked.connect(function () {
                                    root.completion = (root.completion === modelData) ? "" : modelData
                                    root.changed()
                                })
                            }
                        }
                    }
                }
            }

            // genre / decade / franchise
            Repeater {
                model: [
                    { "title": "GENRE",     "opts": "genreOpts",     "sel": "genres" },
                    { "title": "RELEASED",  "opts": "decadeOpts",    "sel": "decades" },
                    { "title": "FRANCHISE", "opts": "franchiseOpts", "sel": "franchises" }
                ]

                delegate: Column {
                    id: section
                    width: body.width
                    spacing: 7 * root.scale_

                    // Captured here: inside the inner Repeater, modelData
                    // refers to the option, not the section.
                    readonly property string selList: modelData.sel
                    readonly property var options: root[modelData.opts]

                    visible: options.length > 0

                    Text {
                        text: modelData.title
                        font.family: T.font.ui
                        font.pixelSize: 9 * root.scale_
                        font.weight: Font.Bold
                        font.letterSpacing: 1.2 * root.scale_
                        color: T.color.textDim
                    }
                    Flow {
                        width: section.width
                        spacing: 6 * root.scale_
                        Repeater {
                            model: section.options
                            delegate: Loader {
                                readonly property var opt: modelData
                                sourceComponent: chip
                                onLoaded: {
                                    var listName = section.selList
                                    var name = opt.name
                                    item.label = name
                                    item.count = opt.count
                                    item.on = Qt.binding(function () {
                                        return root[listName].indexOf(name) !== -1
                                    })
                                    item.picked.connect(function () {
                                        root.toggle(listName, name)
                                    })
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Keys.onPressed: function(event) {
        if (api.keys.isCancel(event) && !event.isAutoRepeat) {
            event.accepted = true
            root.closed()
        } else if (event.key === Qt.Key_Down || event.key === Qt.Key_Right
                   || event.key === Qt.Key_Up || event.key === Qt.Key_Left) {
            event.accepted = true
            root.focusOption(event.key === Qt.Key_Down || event.key === Qt.Key_Right ? 1 : -1)
        } else if (event.key === Qt.Key_F && !event.isAutoRepeat) {
            event.accepted = true
            root.clearAll()
        }
    }
}

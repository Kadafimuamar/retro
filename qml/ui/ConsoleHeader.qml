import QtQuick
import "../js/Theme.js" as T

// Masthead for a console's page: a large mark, the console's name, its
// launch date and how many games you have for it.
//
// The mark is the console's icon from
//     ~/.local/share/pegasus-launcher/cache/consoles/<shortname>.png
// which `pegasus-artwork consoles` fills in, and which you can overwrite
// with your own art. ConsoleMark falls back to the drawn badge for a
// console that has no icon there.
Item {
    id: root

    property real scale_: 1.0
    property var collection: null
    property int gameCount: 0
    property bool isAll: false
    property string headingOverride: ""
    // Home has no game count to put under its name; everything else
    // does, including a console with none.
    property bool countVisible: true
    // A glyph for the rows that are places rather than consoles, the
    // same one the rail shows, so the masthead and the rail agree.
    property url glyph: ""
    property string subtitle: ""
    readonly property var badge: collection
        ? ({ abbr: collection.abbr, brand: collection.brand })
        : ({ abbr: root.headingOverride !== "" ? "\u2605" : "ALL", brand: "other" })

    readonly property string customImage:
        isAll || !collection ? "" : collection.icon

    // Matches the rail's own naming for a row that carries a glyph.
    readonly property string brandForGlyph: "glyph"

    implicitHeight: 64 * scale_

    Row {
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        spacing: 14 * root.scale_

        // ── console icon, or the generated mark ──────────────────────
        ConsoleMark {
            anchors.verticalCenter: parent.verticalCenter
            width: 52 * root.scale_
            height: width
            scale_: root.scale_
            abbr: root.badge.abbr
            brand: String(root.glyph) !== "" ? root.brandForGlyph : root.badge.brand
            glyph: root.glyph
            image: root.customImage
            active: true
        }

        // ── name and facts ───────────────────────────────────────────
        Column {
            anchors.verticalCenter: parent.verticalCenter
            spacing: 3 * root.scale_

            Text {
                textFormat: Text.PlainText
                text: root.headingOverride !== "" ? root.headingOverride
                     : root.isAll ? "Games"
                     : (root.collection ? root.collection.name : "")
                font.family: T.font.display
                font.pixelSize: T.size.title * root.scale_
                font.weight: Font.Bold
                font.letterSpacing: -0.4 * root.scale_
                color: T.color.text
            }

            Row {
                spacing: 10 * root.scale_

                Text {
                    visible: text !== ""
                    textFormat: Text.PlainText
                    text: {
                        if (root.isAll || !root.collection)
                            return ""
                        // Full launch date, not just the year.
                        var d = new Date(root.collection.date)
                        if (isNaN(d.getTime()))
                            return root.collection.date
                        return d.toLocaleDateString(Qt.locale(), "d MMMM yyyy")
                    }
                    font.family: T.font.ui
                    font.features: T.tabular
                    font.pixelSize: T.size.micro * root.scale_
                    color: T.color.textDim
                }
                Text {
                    visible: !root.isAll && root.collection && root.collection.note !== ""
                    textFormat: Text.PlainText
                    text: root.collection ? root.collection.note : ""
                    font.family: T.font.ui
                    font.pixelSize: T.size.micro * root.scale_
                    color: T.color.textDim
                    opacity: 0.8
                }
                Text {
                    visible: root.subtitle !== ""
                    textFormat: Text.PlainText
                    text: root.subtitle
                    font.family: T.font.ui
                    font.pixelSize: T.size.micro * root.scale_
                    color: T.color.textDim
                }
                Text {
                    visible: root.countVisible
                    text: T.plural(root.gameCount, "game", "games")
                    font.family: T.font.ui
                    font.features: T.tabular
                    font.pixelSize: T.size.micro * root.scale_
                    font.weight: Font.Medium
                    color: T.color.accent
                }
            }
        }
    }
}

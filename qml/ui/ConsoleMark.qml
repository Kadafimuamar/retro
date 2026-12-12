import QtQuick
import "../js/Theme.js" as T

// A console's badge: its platform icon when we have one, otherwise a
// squircle in the manufacturer's colour carrying its short mark.
//
// The icons come from iiDB and live in cache/consoles — see
// `pegasus-artwork consoles`. They already arrive square with their own
// rounded edge and coloured rim, so the drawn squircle sits underneath
// as the fallback rather than as a frame around them. The fallback is
// what a console we have no icon for still gets, and what the rail shows
// in the frame or two before an icon has decoded.
Item {
    id: root

    property string abbr: "?"
    property string brand: "other"
    property string image: ""         // console icon, "" for none
    // A glyph drawn on the badge instead of the short mark, for the
    // rows that are not consoles and have no two-letter name. Sits in
    // the same place as the mark, so the rail stays one column.
    //
    // A url rather than a string: a relative string would be resolved
    // here, against ConsoleMark's own directory, no matter which file
    // set it — so the rail and the masthead would need different paths
    // to the same icon. A url is resolved where it is written.
    property url glyph: ""
    readonly property bool hasGlyph: String(root.glyph) !== ""
    property real scale_: 1.0
    property bool active: false
    property bool dim: false          // console with no games yet

    readonly property bool hasImage: icon.status === Image.Ready

    readonly property var brandColours: {
        switch (brand) {
        case "nintendo": return { "a": "#e8404a", "b": "#b4252f" }
        case "sega":     return { "a": "#3d9be0", "b": "#1d63a8" }
        case "sony":     return { "a": "#7b8698", "b": "#4c5565" }
        // Home and Games have coloured glyphs on neutral tiles.
        case "glyph":    return { "a": "#262b33", "b": "#1a1e25" }
        default:         return { "a": "#7f8aa3", "b": "#565f73" }
        }
    }

    opacity: dim ? 0.42 : 1.0
    Behavior on opacity {
        NumberAnimation { duration: T.anim.fast }
    }

    Rectangle {
        anchors.fill: parent
        radius: width * 0.3           // squircle, matching the game tiles
        gradient: Gradient {
            GradientStop { position: 0.0; color: root.brandColours.a }
            GradientStop { position: 1.0; color: root.brandColours.b }
        }

        // A sheen along the top edge keeps the badge from reading flat.
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: parent.height * 0.45
            radius: parent.radius
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#2BFFFFFF" }
                GradientStop { position: 1.0; color: "#00FFFFFF" }
            }
        }
    }

    // Outline brightens on the active row. An icon carries its own rim
    // and covers this; a second ring would read as a double border.
    Rectangle {
        anchors.fill: parent
        radius: width * 0.3
        color: "transparent"
        border.width: 1
        border.color: root.active ? T.color.text : T.color.stroke
        Behavior on border.color {
            ColorAnimation { duration: T.anim.fast }
        }
    }

    Text {
        anchors.centerIn: parent
        width: parent.width - 4 * root.scale_
        horizontalAlignment: Text.AlignHCenter
        visible: !root.hasImage && !root.hasGlyph
        textFormat: Text.PlainText
        text: root.abbr
        font.family: T.font.ui
        font.weight: Font.Black
        // Long marks (SNES, GCN) need to step down to stay inside the badge.
        font.pixelSize: (root.abbr.length >= 4 ? 9
                       : root.abbr.length === 3 ? 10.5 : 12) * root.scale_
        font.letterSpacing: -0.3 * root.scale_
        color: "#ffffff"
        elide: Text.ElideRight
    }

    Image {
        id: mark
        anchors.centerIn: parent
        width: Math.round(parent.width * 0.72)
        height: width
        visible: root.hasGlyph && !root.hasImage
        source: root.glyph
        fillMode: Image.PreserveAspectFit
        // SVG: tell Qt what to rasterise at, or it renders the
        // document's own 24px and the badge shows a blurred stamp.
        sourceSize.width: Math.round(width * 2)
        sourceSize.height: Math.round(width * 2)
        smooth: true
    }

    Image {
        id: icon
        anchors.fill: parent
        source: root.image
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        // The source art is 1024px square; decoding it at that size for a
        // 32px badge is most of a rail's worth of memory for nothing.
        sourceSize.width: Math.round(parent.width * 2)
        sourceSize.height: Math.round(parent.height * 2)
        visible: root.hasImage
        // The drawn mark is already on screen underneath, so fading in
        // reads as the badge resolving rather than as a pop.
        opacity: root.hasImage ? 1 : 0
        Behavior on opacity {
            NumberAnimation { duration: T.anim.fast }
        }
    }
}

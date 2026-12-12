import QtQuick
import "../js/Theme.js" as T

// The frontend's ground: one consistent charcoal, everywhere.
//
// This used to show the pointed-at game's artwork, blurred. That made the
// background change colour on every hover, so no two screenshots of the
// launcher looked alike and text contrast drifted with whatever cover was
// under the cursor. Artwork now appears only where it belongs — on the
// tiles and the game page — and the frame around it stays put.
//
// The `game` property is retained so callers need not change; it is
// deliberately unused.
Item {
    id: root

    property var game: null          // intentionally ignored
    property real scale_: 1.0

    Rectangle {
        anchors.fill: parent
        color: T.color.ground
    }

    // A very slight vertical lift, just enough that a large flat area
    // does not look like a rendering failure. Both stops are charcoal;
    // the difference is a few percent of lightness.
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#1d2126" }
            GradientStop { position: 0.55; color: T.color.ground }
            GradientStop { position: 1.0; color: "#17191d" }
        }
    }
}

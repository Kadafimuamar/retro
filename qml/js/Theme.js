.pragma library

// ── Retro ─────────────────────────────────────────────────────────
// Structure borrowed from iiSU — squircle tiles, a centre title pill, a
// bottom dock — on a consistent charcoal ground rather than a blurred
// game backdrop. Artwork belongs on the tiles and the game page; letting
// it tint the whole frame made contrast drift from game to game.
//
// Adapted for desktop: pointer affordances replace controller hints, and
// a left rail replaces the handheld's category dock, because 20-odd
// systems do not fit in a dock.

var color = {
    // ── a near-black ground ──────────────────────────────────────────
    // The background no longer takes its colour from whatever game is
    // under the cursor. Surfaces step up in lightness from the ground so
    // hierarchy reads without needing artwork behind them.
    //
    // The steps are small on purpose: against a ground this dark, a
    // surface only has to lift a little before it reads as a panel, and
    // the box art is the only thing on the page that should be bright.
    ground:     "#0a0b0d",   // the whole frontend sits on this
    groundDeep: "#000000",   // behind the ground: dock strip, lightbox
    surface:    "#131519",   // rail, panels, pills
    surfaceUp:  "#1c1f24",   // hovered row, input field
    surfacePress: "#24282f",

    // Kept under their old names so components do not all need editing;
    // they are now solid near-blacks rather than translucent glass.
    glass:      "#131519",
    glassSoft:  "#101216",
    glassLift:  "#1c1f24",
    glassPress: "#24282f",

    // Hairlines, a touch lighter than the surface they divide.
    stroke:     "#262a31",
    strokeSoft: "#1a1d22",
    line:       "#262a31",
    lineSoft:   "#1a1d22",

    // Text
    text:       "#e8eaee",
    textMid:    "#a6adb8",
    textDim:    "#737b86",

    // One accent, unchanged — the desktop's own blue.
    accent:     "#83b5ff",
    accentDeep: "#4a86e0",
    accentGlow: "#8C82B5FF",

    gold:       "#f0c468",
    good:       "#6fcf97",   // completed
    shadow:     "#000000",

    bg:         "#0a0b0d",
    bgDeep:     "#000000"
}

var font = {
    ui:   "Inter",
    // Inter's optical size for large text: tighter spacing and smaller
    // apertures, which is what keeps a 34px heading from looking like
    // body text that was scaled up.
    display: "Inter Display",
    // Kept for what is genuinely machine text — a filesystem path in
    // the cover picker. It used to set every number on screen as well,
    // and a counter rail of slashed zeroes at 8px reads as a terminal
    // someone left open, not as part of the shelf.
    mono: "JetBrains Mono"
}

// Numerals that line up in a column.
//
// Inter's default figures are proportional: a 1 is narrower than a 0,
// so a stack of counts down the rail sits on a ragged right edge and
// jitters as the numbers change. `tnum` is the OpenType feature that
// puts every digit on the same advance width. Pass it to font.features
// on anything whose numbers are read as a column or a table — counts,
// years, durations — and leave it off running prose, where proportional
// figures are the better read.
var tabular = { "tnum": 1 }

// Authored at 1080p; scales linearly. 1440p lands on 1.333.
function scaleFor(screenHeight) {
    if (!screenHeight || screenHeight <= 0)
        return 1.0
    return Math.max(0.8, Math.min(2.0, screenHeight / 1080.0))
}

var size = {
    // 10px was a mono size, and mono carries its own width. Inter at
    // the same nominal size reads smaller, so the floor moves up: this
    // is a label you are meant to read at a glance from a metre away,
    // not a footnote.
    micro:  11,
    small:  12,
    body:   13,
    medium: 15,
    large:  19,
    title:  24,
    hero:   34,
    // The game page's masthead, for a game with no wordmark to show.
    display: 46
}

var metric = {
    railWidth:   236,
    topbarH:     64,
    dockH:       62,
    pad:         18,
    // Room between tiles. The reference packs them tight; at that
    // spacing a wall of box art reads as one busy texture rather than
    // as a shelf of individual games. Widening the gap also drops the
    // grid by a column, which makes each tile slightly LARGER rather
    // than smaller — the covers gain room twice over.
    gap:         20,
    pillH:       38,
    pillRadius:  19,
    panelRadius: 18,

    // Tiles are SQUARE. The reference uses square icons; portrait box art
    // is centre-cropped to fit, which is what iiSU does with box art too.
    // Target tile AREA, which sets how many columns fit and therefore
    // how many rows do. 132 left five rows on a 1440p screen; 124 fits
    // a sixth, at the cost of the covers being about a tenth smaller
    // and the grid gaining a column.
    tile:        124,
    // The corner the covers themselves are drawn with: measured off the
    // iiSU box arts, whose outer radius is 70px on a 1024px square. The
    // tile used to round at ~22%, three times rounder than the art, so
    // its clip cut straight through each cover's frame and corner badge
    // and the selection ring traced a shape the artwork did not have.
    artCorner:   0.068,
    tileRadius:  30,     // ceiling, for a tile large enough to need one
    ratio:       1.0,

    // The detail page still shows box art at its true portrait ratio;
    // only the home-screen grid is square.
    coverRatio:  1.4,
    cardRadius:  14,
    radius:      12,
    topbarHeight: 64
}

var anim = {
    fast:   130,
    normal: 200,
    slow:   320
}

// ── formatting ───────────────────────────────────────────────────────

function playTime(seconds) {
    if (!seconds || seconds <= 0)
        return ""
    if (seconds < 60)
        return seconds + "s"
    var mins = Math.round(seconds / 60)
    if (mins < 60)
        return mins + " min"
    var hours = Math.floor(mins / 60)
    var rem = mins % 60
    return rem > 0 ? (hours + " h " + rem + " min") : (hours + " h")
}

function lastPlayed(date) {
    if (!date || isNaN(date.getTime()) || date.getFullYear() < 1980)
        return ""
    var days = Math.floor((new Date() - date) / 86400000)
    if (days <= 0) return "Today"
    if (days === 1) return "Yesterday"
    if (days < 30) return days + " days ago"
    return date.toLocaleDateString(Qt.locale(), "d MMM yyyy")
}

function releaseDate(game) {
    if (!game)
        return ""
    var d = game.release
    if (d && !isNaN(d.getTime()) && d.getFullYear() > 1900) {
        if (game.releaseMonth > 0 && game.releaseDay > 0)
            return d.toLocaleDateString(Qt.locale(), "d MMMM yyyy")
        if (game.releaseMonth > 0)
            return d.toLocaleDateString(Qt.locale(), "MMMM yyyy")
    }
    if (game.releaseYear > 0)
        return String(game.releaseYear)
    return ""
}

function plural(n, one, many) {
    return n + " " + (n === 1 ? one : many)
}

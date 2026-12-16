.pragma library

// Sort modes. 'key' is what the C++ filter model understands; the
// library already writes a sort title that encodes series, sub-series
// and release order, so "Franchise" is a plain string comparison.
var MODES = [
    { label: "Franchise",    key: "franchise",   ascending: true  },
    { label: "Title",        key: "title",       ascending: true  },
    { label: "Release year", key: "releaseYear", ascending: true  },
    { label: "Last played",  key: "lastPlayed",  ascending: false },
    { label: "Play time",    key: "playTime",    ascending: false },
    { label: "Recently added", key: "added",    ascending: false }
]

function label(index) { var m = MODES[index]; return m ? m.label : MODES[0].label }
function key(index)   { var m = MODES[index]; return m ? m.key : MODES[0].key }
function defaultAscending(index) { var m = MODES[index]; return m ? m.ascending : true }
function next(index) { return (index + 1) % MODES.length }
function prev(index) { return (index - 1 + MODES.length) % MODES.length }

// Saved by name, not by position, so reordering this list can never
// silently move someone's choice onto a different mode.
function indexOfLabel(name) {
    for (var i = 0; i < MODES.length; i++)
        if (MODES[i].label === name) return i
    return 0
}
function restore(stored) {
    if (typeof stored === "string" && stored !== "") return indexOfLabel(stored)
    return 0
}

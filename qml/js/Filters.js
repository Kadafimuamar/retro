.pragma library

// What is left of the old filter library.
//
// Genre splitting, decade bucketing, franchise lookup and completion
// state all moved into the C++ model, which is the only place that
// needs them now — the panel asks the model for its own vocabulary
// instead of recomputing it over every game on every change.

var COMPLETION_LABELS = {
    "unplayed":  "Not played",
    "playing":   "Playing",
    "completed": "Completed"
}
var COMPLETION_ORDER = ["unplayed", "playing", "completed"]

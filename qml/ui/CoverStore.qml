import QtQuick

Item {
    id: root

    // Older development builds load the checkout's QML directly and have
    // no private cover store. Keep imported artwork visible in those builds.
    readonly property bool supported: typeof api.covers.urlFor === "function"
    property int revision: 0
    signal failed(var game, string reason)

    function canEdit(game) {
        return supported && !!game && game.id !== ""
    }

    function urlFor(game) {
        // Read the revision so existing image bindings update after a write.
        const current = revision
        return supported && game ? api.covers.urlFor(game) : ""
    }

    function hasOverride(game) {
        return urlFor(game) !== ""
    }

    function apply(game, sourceUrl) {
        return canEdit(game) && api.covers.apply(game, sourceUrl) !== ""
    }

    function reset(game) {
        return canEdit(game) && api.covers.reset(game)
    }

    Connections {
        target: api.covers
        function onChanged() { root.revision++ }
        function onFailed(game, reason) { root.failed(game, reason) }
    }
}

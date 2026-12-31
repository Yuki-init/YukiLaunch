pragma Singleton
import QtQuick

// Colours and shapes from theme.json (Config.theme: the built-in theme with the user's theme merged over it).
QtObject {
    readonly property var colors: Config.theme.colors
    readonly property color bg: colors.bg
    readonly property color bg2: colors.bg2
    readonly property color surface: colors.surface
    readonly property color surface2: colors.surface2
    readonly property color selection: colors.selection
    readonly property color accent: colors.accent
    readonly property color text: colors.text
    readonly property color dim: colors.dim
    readonly property color row: Qt.tint(dim, Qt.alpha(text, 0.19)) // unselected list rows: between dim and text
    readonly property color favorite: colors.favorite
    readonly property color danger: colors.danger
    readonly property color shade: colors.shade
    readonly property string font: Config.theme.font || Qt.application.font.family
    readonly property real radius: Config.theme.radius   // in units
    readonly property bool backdrop: Config.theme.backdrop
    // a colour for each system by its place in the row, those side by side far apart: for tiles with white on them
    function tile(index) { return Qt.hsla((0.58 + index * 0.61803) % 1, 0.62, 0.38, 1) }
}

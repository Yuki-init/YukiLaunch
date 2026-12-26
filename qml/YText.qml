import QtQuick

// Text sized in units: size 4 is 4% of the screen's short side (19 px at 480p, 58 px at 1440p).
Text {
    property real size: 4
    property bool muted: false
    color: muted ? Theme.dim : Theme.text
    font.family: Theme.font
    font.pixelSize: Math.max(9, Math.round(Units.u * size))
    elide: Text.ElideRight
    textFormat: Text.PlainText
    // hinted glyphs where pixels are few, distance fields where they are many
    renderType: Units.u < 8 ? Text.NativeRendering : Text.QtRendering
}

import QtQuick

// helpsystem: YukiLaunch's button hints in the theme's font and colours. Each is also a touch button.
EsItem {
    id: h
    readonly property real fontPx: Math.max(6, v("fontSize", 0.035) * vs)
    readonly property real glyphH: fontPx * 1.15 * v("entryRelativeScale", 1)
    readonly property var hints: viewName === "gamelist"
        ? [{ key: "accept", text: "Launch" }, { key: "back", text: "Back" },
           { key: "favorite", text: Nav.game.favorite ? "Unfavorite" : "Favorite" }, { key: "menu", text: "Menu" }]
        : [{ key: "accept", text: "Open" }, { key: "menu", text: "Menu" }]
    boxW: row.implicitWidth
    boxH: row.implicitHeight
    x: v("pos", [0.012, 0.9515])[0] * vw - origin[0] * width
    y: v("pos", [0.012, 0.9515])[1] * vh - origin[1] * height

    FontLoader { id: fl; source: h.v("fontPath", "") }
    Row {
        id: row
        spacing: h.v("entrySpacing", 0.00833) * h.vw
        Repeater {
            model: h.hints
            delegate: Row {
                required property var modelData
                spacing: h.v("iconTextSpacing", 0.00416) * h.vw
                Rectangle {
                    readonly property string label: Input.labels[modelData.key] || "?"
                    anchors.verticalCenter: parent.verticalCenter
                    height: h.glyphH
                    width: label.length <= 1 ? height : glyph.implicitWidth + height * 0.7
                    radius: height / 2
                    color: "transparent"
                    border.color: h.v("iconColor", "#777777")
                    border.width: Math.max(1, Math.round(height * 0.08))
                    Text {
                        id: glyph
                        anchors.centerIn: parent
                        text: parent.label
                        color: h.v("iconColor", "#777777")
                        font.family: fl.status === FontLoader.Ready ? fl.font.family : Theme.font
                        font.pixelSize: h.glyphH * 0.58
                        font.bold: true
                    }
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: EsData.letterCase(modelData.text, h.v("letterCase", "uppercase"))
                    color: h.v("textColor", "#777777")
                    font.family: fl.status === FontLoader.Ready ? fl.font.family : Theme.font
                    font.pixelSize: h.fontPx
                    renderType: h.fontPx < 28 ? Text.NativeRendering : Text.QtRendering
                }
                TapHandler { onTapped: Nav.action(modelData.key) }
            }
        }
    }
}

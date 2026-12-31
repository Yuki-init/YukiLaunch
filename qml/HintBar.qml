import QtQuick

// The button hints. Each one is also a touch target that does what the button does.
Row {
    id: bar
    property var hints: []   // [{ key: "accept", text: "Launch" }, ...]
    property bool solid: false
    spacing: Units.px(3.5)
    Repeater {
        model: bar.hints
        delegate: Item {
            required property var modelData
            width: row.width
            height: Units.px(8)
            Row {
                id: row
                anchors.verticalCenter: parent.verticalCenter
                spacing: Units.px(1.4)
                ButtonGlyph {
                    anchors.verticalCenter: parent.verticalCenter
                    solid: bar.solid
                    label: Input.labels[modelData.key] || "?"
                }
                YText {
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.text
                    size: 3.2
                    muted: !bar.solid
                }
            }
            TapHandler { onTapped: Nav.action(modelData.key) }
        }
    }
}

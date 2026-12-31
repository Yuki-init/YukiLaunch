import QtQuick

// On-screen keys, six across by the alphabet, as on consoles: with a d-pad that is quicker to find than QWERTY.
// 36 letters and digits, then a row shared by the other keys. For Search and Store.
Item {
    id: board
    property var keys: []
    property int current: -1          // -1: the selection is elsewhere
    property real keyW: Units.px(8.6)
    signal pressed(int key)
    readonly property real rowH: Math.min(height / 7, Units.px(11))
    readonly property real wideW: keyW * 6 / Math.max(1, keys.length - 36)
    width: keyW * 6
    Repeater {
        model: board.keys
        delegate: Item {
            id: k
            required property int index
            required property string modelData
            readonly property bool wide: index >= 36
            readonly property bool named: modelData.length > 1
            readonly property bool selected: index === board.current
            x: wide ? (index - 36) * board.wideW : (index % 6) * board.keyW
            y: (wide ? 6 : Math.floor(index / 6)) * board.rowH
            width: wide ? board.wideW : board.keyW
            height: board.rowH
            Rectangle {
                anchors.fill: parent
                anchors.margins: Units.px(0.4)
                radius: Units.px(Theme.radius)
                color: k.selected ? Theme.selection : Theme.surface
                border.color: k.selected ? Theme.accent : "transparent"
                border.width: Units.px(0.3)
                YText {
                    anchors.centerIn: parent
                    text: !k.named ? k.modelData.toUpperCase()
                          : k.width < Units.px(12) ? ({ "delete": "Del", "done": "OK" })[k.modelData] || k.modelData
                          : k.modelData.charAt(0).toUpperCase() + k.modelData.slice(1)
                    size: k.named ? 3 : 4
                    font.bold: k.selected
                    color: k.selected ? Theme.text : Theme.row
                }
            }
            TapHandler { onTapped: board.pressed(k.index) }
        }
    }
}

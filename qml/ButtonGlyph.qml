import QtQuick

// A pad button or key, drawn (not an image): a circle for one letter, a pill for a word.
Rectangle {
    property string label: "A"
    property bool solid: false // filled, the letter cut out
    readonly property bool round: label.length <= 1
    height: Units.px(4.8)
    width: round ? height : t.implicitWidth + height * 0.8
    radius: height / 2
    color: solid ? Theme.text : "transparent"
    border.color: Theme.text
    border.width: Math.max(1, Math.round(Units.u * 0.3))
    YText {
        id: t
        anchors.centerIn: parent
        text: parent.label
        color: parent.solid ? Theme.bg : Theme.text
        size: parent.round ? 3 : 2.5
        font.bold: true
    }
}

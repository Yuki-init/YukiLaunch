import QtQuick
import Yuki

// The time in seven-segment digits, like a bedside clock's. Letters (am, pm) are plain text.
Row {
    id: root
    property color color: Theme.dim
    property real size: Units.px(7) // a digit's height
    spacing: size * 0.16
    readonly property var lit: ["1110111", "0010010", "1011101", "1011011", "0111010", "1101011", "1101111", "1010010", "1111111", "1111011"]
    Repeater {
        model: Device.time.split("")
        delegate: Item {
            id: digit
            required property string modelData
            readonly property int n: "0123456789".indexOf(modelData)
            readonly property real t: Math.max(1, Math.round(root.size * 0.12))
            width: n >= 0 ? Math.round(root.size * 0.54) : modelData === ":" ? t * 1.4 : letter.implicitWidth
            height: root.size
            Repeater { // top, upper left, upper right, middle, lower left, lower right, bottom
                model: digit.n >= 0 ? 7 : 0
                Rectangle {
                    required property int index
                    readonly property bool flat: index % 3 === 0
                    readonly property real half: (digit.height - digit.t) / 2
                    x: flat ? digit.t * 0.6 : index === 1 || index === 4 ? 0 : digit.width - digit.t
                    y: flat ? index / 3 * half : (index > 3 ? half : 0) + digit.t * 0.6
                    width: flat ? digit.width - digit.t * 1.2 : digit.t
                    height: flat ? digit.t : half - digit.t * 0.2
                    radius: digit.t / 2
                    color: root.color
                    opacity: root.lit[digit.n][index] === "1" ? 1 : 0.1
                }
            }
            Repeater {
                model: digit.modelData === ":" ? 2 : 0
                Rectangle { required property int index; y: digit.height * (index ? 0.64 : 0.24); width: digit.t * 1.2; height: width; radius: width / 2; color: root.color }
            }
            YText { id: letter; visible: digit.n < 0 && digit.modelData !== ":"; anchors.bottom: parent.bottom; text: visible ? digit.modelData : ""; size: 3.4; color: root.color }
        }
    }
}

import QtQuick

// An image multiplied by a colour, as ES-DE's color property. Tinted images are tinted once, while decoding
// (image://tint, TintProvider); white leaves the image as it is.
Item {
    id: root
    property url source
    property color tint: "white"
    property int fillMode: Image.Stretch
    property bool mirror: false
    property bool smooth: true
    property size decodeSize: Qt.size(0, 0)
    readonly property real implicitRatio: img.implicitHeight > 0 ? img.implicitWidth / img.implicitHeight : 0
    readonly property real implicitW: img.implicitWidth
    readonly property real implicitH: img.implicitHeight
    readonly property bool ready: img.status === Image.Ready
    readonly property bool tinted: tint.r < 0.999 || tint.g < 0.999 || tint.b < 0.999 || tint.a < 0.999

    Image {
        id: img
        anchors.fill: parent
        source: root.source == "" ? ""
              : root.tinted ? "image://tint/" + encodeURIComponent(root.tint.toString()) + "/" + encodeURIComponent(root.source.toString())
              : root.source
        fillMode: root.fillMode
        mirror: root.mirror
        smooth: root.smooth
        asynchronous: true
        sourceSize: root.decodeSize
    }
}

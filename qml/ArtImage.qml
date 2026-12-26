import QtQuick

// Box art, screenshots, logos. One source file for every screen: decoded at the size it is shown (rounded up to
// a multiple of 64 device pixels), so a 640x480 handheld holds a 640x480 decode, a 1440p monitor a 1440p one.
Item {
    id: root
    property url source
    property int fillMode: Image.PreserveAspectFit
    property string placeholder: ""       // text shown when there is no image
    property real radius: 0
    property int verticalAlignment: Image.AlignVCenter
    property int horizontalAlignment: Image.AlignHCenter
    property real decodeScale: 1        // < 1: decode smaller than shown (faint backdrops)
    readonly property bool ready: img.status === Image.Ready
    readonly property real paintedWidth: img.paintedWidth
    readonly property real paintedHeight: img.paintedHeight

    Rectangle {
        anchors.fill: parent
        visible: root.placeholder !== "" && !root.ready
        radius: root.radius
        color: Theme.surface
        border.color: Theme.surface2
        border.width: Units.px(0.3)
        Icon {
            anchors.centerIn: parent
            anchors.verticalCenterOffset: -parent.height * 0.08
            name: "gamepad"
            size: Math.min(root.width, root.height) / Units.u * 0.3
            color: Theme.surface2
        }
        YText {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: parent.height * 0.1
            width: parent.width * 0.85
            horizontalAlignment: Text.AlignHCenter
            text: root.placeholder
            size: 3.2
            muted: true
            wrapMode: Text.WordWrap
            maximumLineCount: 2
        }
    }
    Image {
        id: img
        anchors.fill: parent
        source: root.source
        fillMode: root.fillMode
        verticalAlignment: root.verticalAlignment
        horizontalAlignment: root.horizontalAlignment
        asynchronous: true
        smooth: true
        sourceSize.width: Units.texture(root.width * root.decodeScale)
        sourceSize.height: Units.texture(root.height * root.decodeScale)
        opacity: status === Image.Ready ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
    }
}

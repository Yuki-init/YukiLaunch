import QtQuick
import Yuki

// A folder with a system's logo or short name on it, in a pastel of the accent colour.
Item {
    id: root
    property string label
    property url logo
    property string icon
    property bool plain: false // nothing written on it
    readonly property color base: Qt.hsla(Theme.accent.hslHue < 0 ? 0.7 : Theme.accent.hslHue, Math.min(0.5, Theme.accent.hslSaturation), 0.76, 1)
    readonly property real r: height * 0.06
    Rectangle { // tab and back
        y: parent.height * 0.08
        width: parent.width * 0.45
        height: parent.height * 0.3
        radius: root.r
        color: Qt.darker(root.base, 1.17)
    }
    Rectangle {
        y: parent.height * 0.15
        width: parent.width
        height: parent.height * 0.8
        radius: root.r
        color: Qt.darker(root.base, 1.17)
    }
    Rectangle { // a sheet of paper
        x: parent.width * 0.4
        y: parent.height * 0.12
        width: parent.width * 0.5
        height: parent.height * 0.4
        radius: root.r / 2
        rotation: -5
        antialiasing: true
        color: "#dff1fa"
    }
    Rectangle { // front
        id: front
        y: parent.height * 0.25
        width: parent.width
        height: parent.height * 0.73
        radius: root.r
        border.color: Qt.darker(root.base, 1.12)
        border.width: Math.max(1, Units.px(0.25))
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.lighter(root.base, 1.1) }
            GradientStop { position: 1; color: root.base }
        }
        ArtImage {
            id: art
            visible: !root.plain
            anchors.fill: parent
            anchors.margins: parent.height * 0.14
            source: root.plain ? "" : root.logo
        }
        Icon {
            anchors.centerIn: parent
            visible: !root.plain && !art.ready && root.icon !== ""
            name: root.icon
            color: "#ffffff"
            size: front.height / Units.u * 0.55
        }
        YText {
            anchors.centerIn: parent
            visible: !root.plain && !art.ready && root.icon === ""
            width: parent.width * 0.9
            horizontalAlignment: Text.AlignHCenter
            text: root.label
            size: Math.min(front.height / Units.u * 0.5, front.width / Units.u * 1.12 / Math.max(3, root.label.length))
            font.bold: true
            color: "#ffffff"
            style: Text.Outline
            styleColor: Qt.darker(root.base, 1.75)
        }
    }
}

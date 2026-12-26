import QtQuick

// systemstatus: the battery (no Wi-Fi or Bluetooth indicators yet).
EsItem {
    id: s
    visible: Device.battery >= 0
    readonly property real h: v("height", 0.035) * vh
    readonly property color col: v("color", "#ffffff")
    readonly property real fontPx: h * v("textRelativeScale", 0.8) * 0.8
    origin: v("origin", [1, 0])
    boxW: row.implicitWidth + 2 * v("backgroundHorizontalPadding", 0) * vw
    boxH: h + 2 * v("backgroundVerticalPadding", 0) * vh
    FontLoader { id: fl; source: s.v("fontPath", "") }
    Rectangle {
        anchors.fill: parent
        visible: s.p.backgroundColor !== undefined
        color: s.v("backgroundColor", "transparent")
        radius: s.v("backgroundCornerRadius", 0) * s.vw
    }
    Row {
        id: row
        anchors.centerIn: parent
        spacing: s.h * 0.25
        Item {
            anchors.verticalCenter: parent.verticalCenter
            width: s.h * 1.7
            height: s.h * 0.8
            Rectangle {
                id: body
                width: parent.width - s.h * 0.12
                height: parent.height
                radius: height * 0.2
                color: "transparent"
                border.color: s.col
                border.width: Math.max(1, s.h * 0.08)
                Rectangle {
                    x: parent.border.width * 1.8
                    y: x
                    height: parent.height - 2 * x
                    width: Math.max(0, (parent.width - 2 * x) * Device.battery / 100)
                    radius: parent.radius * 0.5
                    color: s.col
                }
            }
            Rectangle {
                anchors.left: body.right
                anchors.verticalCenter: body.verticalCenter
                width: s.h * 0.12
                height: body.height * 0.45
                color: s.col
            }
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: Device.battery + "%"
            color: s.col
            font.family: fl.status === FontLoader.Ready ? fl.font.family : Theme.font
            font.pixelSize: s.fontPx
        }
    }
}

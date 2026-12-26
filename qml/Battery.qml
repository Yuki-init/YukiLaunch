import QtQuick

Item {
    width: Units.px(7)
    height: Units.px(3.4)
    readonly property real line: Math.max(1, Math.round(Units.u * 0.3))
    readonly property color tint: Device.charging ? Theme.accent : Device.battery <= 15 ? Theme.danger : Theme.dim
    Rectangle {
        id: body
        width: parent.width - nub.width
        height: parent.height
        radius: height * 0.22
        color: "transparent"
        border.color: parent.tint
        border.width: parent.line
        Rectangle {
            x: parent.border.width * 2
            y: x
            height: parent.height - 2 * x
            width: Math.max(0, (parent.width - 2 * x) * Device.battery / 100)
            radius: parent.radius * 0.5
            color: parent.parent.tint
        }
    }
    Rectangle {
        id: nub
        anchors.left: body.right
        anchors.verticalCenter: body.verticalCenter
        width: Math.max(1, Math.round(Units.u * 0.5))
        height: body.height * 0.45
        color: parent.tint
    }
}

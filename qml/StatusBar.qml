import QtQuick

Row {
    spacing: Units.px(2)
    YText {
        anchors.verticalCenter: parent.verticalCenter
        text: Device.time
        size: 3.2
        muted: true
    }
    Battery {
        anchors.verticalCenter: parent.verticalCenter
        visible: Device.battery >= 0
    }
}

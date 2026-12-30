import QtQuick

Row {
    spacing: Units.px(2)
    Icon {
        visible: Player.music
        anchors.verticalCenter: parent.verticalCenter
        name: Player.paused ? "pause" : "music"
        color: Theme.accent
        size: 3.6
    }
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

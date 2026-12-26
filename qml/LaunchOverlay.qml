import QtQuick

// Shown for the moment between pressing Launch and the emulator taking the screen.
Rectangle {
    anchors.fill: parent
    color: Theme.bg
    opacity: Launcher.state === "starting" ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 160 } }
    Column {
        anchors.centerIn: parent
        width: parent.width * 0.85
        spacing: Units.px(2)
        Icon {
            anchors.horizontalCenter: parent.horizontalCenter
            name: "yuki"
            color: Theme.accent
            size: 12
            RotationAnimation on rotation { from: 0; to: 60; duration: 900; loops: Animation.Infinite; running: Launcher.state === "starting" }
        }
        YText {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: Launcher.gameName
            size: 5
            font.bold: true
        }
        YText {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "Starting…"
            size: 3.4
            muted: true
        }
    }
}

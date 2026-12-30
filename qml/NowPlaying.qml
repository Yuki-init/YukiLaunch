import QtQuick

// The track that is playing: its name, how far it is, and touch buttons. Takes no room when there is none.
Rectangle {
    id: bar
    height: Player.music ? Units.px(13) : 0
    visible: Player.music
    radius: Units.px(Theme.radius)
    color: Theme.surface
    function time(s) { return Math.floor(s / 60) + ":" + String(Math.floor(s % 60)).padStart(2, "0") }

    Item {
        id: button
        width: Units.px(11)
        height: parent.height
        Icon { anchors.centerIn: parent; name: Player.paused ? "play" : "pause"; color: Theme.accent; size: 6 }
        TapHandler { onTapped: Player.togglePause() }
    }
    Column {
        anchors.left: button.right
        anchors.right: clock.left
        anchors.rightMargin: Units.px(2)
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: -Units.px(0.6)
        YText { width: parent.width; text: Player.title; size: 3.6; font.bold: true }
        YText { width: parent.width; text: Player.artist; visible: text !== ""; size: 2.8; muted: true }
    }
    YText {
        id: clock
        anchors.right: parent.right
        anchors.rightMargin: Units.px(2.5)
        anchors.verticalCenter: parent.verticalCenter
        text: bar.time(Player.position) + (Player.duration > 0 ? " / " + bar.time(Player.duration) : "")
        size: 2.8
        muted: true
    }
    Rectangle {
        anchors.bottom: parent.bottom
        anchors.left: button.right
        anchors.right: parent.right
        anchors.rightMargin: Units.px(2.5)
        anchors.bottomMargin: Units.px(1.2)
        height: Units.px(0.6)
        radius: height / 2
        color: Theme.surface2
        Rectangle {
            height: parent.height
            radius: height / 2
            width: parent.width * (Player.duration > 0 ? Math.min(1, Player.position / Player.duration) : 0)
            color: Theme.accent
        }
    }
}

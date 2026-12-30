import QtQuick
import Yuki

// Pocket, top: the selected system's or game's banner, large, with its name in a bubble under it. Display only.
Window {
    id: win
    color: Theme.bg
    readonly property bool games: Nav.view === "games"

    Background { anchors.fill: parent; inGames: win.games; backdrop: win.games ? (Nav.game.shot || "") : "" }
    StatusBar {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: Units.px(3.5)
        z: 1
    }
    YText {
        x: Units.px(4)
        y: Units.px(4)
        width: parent.width * 0.6
        text: win.games ? Nav.system.fullName || "" : "YukiLaunch"
        size: 3.6
        muted: true
    }

    ArtImage {
        id: banner
        visible: win.games
        x: Units.px(6)
        y: Units.px(12)
        width: parent.width - 2 * x
        height: bubble.y - y - Units.px(3)
        source: win.games ? Nav.game.hero || "" : ""
        placeholder: Nav.game.name || ""
        radius: Units.px(Theme.radius)
    }
    Item {
        visible: !win.games
        anchors.fill: banner
        ArtImage {
            id: logo
            anchors.centerIn: parent
            width: parent.width * 0.7
            height: parent.height * 0.7
            source: win.games ? "" : Nav.system.logo || ""
        }
        Icon {
            anchors.centerIn: parent
            visible: !logo.ready
            name: Nav.system.icon || "gamepad"
            color: Nav.system.kind === "favorites" ? Theme.favorite : Theme.accent
            size: 38
        }
    }
    Rectangle {
        id: bubble
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Units.px(4)
        width: parent.width - Units.px(12)
        height: Units.px(16)
        radius: Units.px(4)
        color: Theme.surface
        border.color: Theme.surface2
        border.width: Units.px(0.3)
        Column {
            anchors.centerIn: parent
            width: parent.width - Units.px(8)
            spacing: Units.px(0.6)
            YText {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: win.games ? Nav.game.name || "" : Nav.system.fullName || ""
                size: 5
                font.bold: true
            }
            YText {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                visible: text !== ""
                text: win.games ? [Nav.game.year, Nav.game.developer, Nav.game.genre].filter(s => s).join("  ·  ")
                                : (Nav.system.count || 0) + (Nav.system.count === 1 ? " game" : " games")
                size: 3.1
                muted: true
            }
        }
    }

    Rectangle { // settings below: what the selected one does
        anchors.fill: parent
        color: Theme.bg
        visible: Settings.open
        Column {
            anchors.centerIn: parent
            width: parent.width * 0.8
            spacing: Units.px(3)
            YText {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: Settings.label
                size: 6.5
                font.bold: true
            }
            YText {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: Settings.description
                size: 4.4
                muted: true
            }
        }
    }
}

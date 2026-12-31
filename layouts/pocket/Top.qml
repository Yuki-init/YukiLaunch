import QtQuick
import Yuki

// Pocket, top: a bright square with the other tiles standing round it, faint, and the selected one's picture in the
// middle, which says its name in a speech bubble. Display only.
Window {
    id: win
    color: Theme.bg
    readonly property bool games: Nav.view === "games"

    Background { anchors.fill: parent; inGames: win.games; backdrop: win.games ? (Nav.game.shot || "") : "" }
    Rectangle { // the floor
        anchors.horizontalCenter: parent.horizontalCenter
        y: parent.height * 0.56
        width: parent.width * 1.5
        height: width
        radius: width / 2
        color: Qt.alpha(Theme.surface, 0.55)
    }
    Repeater { // the tiles before and after it, further off the further along: left, right, left...
        model: 6
        delegate: Rectangle {
            id: other
            required property int index
            readonly property int step: (index >> 1) + 1
            readonly property int at: (win.games ? Nav.gameIndex : Nav.systemIndex) + (index % 2 ? step : -step)
            readonly property var row: win.games ? (Nav.games.revision, Nav.games.get(at)) : (Nav.systems.revision, Library.systemCount, Nav.systems.get(at))
            visible: row.name !== undefined
            width: Units.px(17 - step * 2.5)
            height: width
            radius: width * 0.17
            x: win.width * (index % 2 ? [0.79, 0.88, 0.71][step - 1] : [0.08, 0.02, 0.2][step - 1])
            y: win.height * [0.44, 0.24, 0.15][step - 1]
            opacity: 0.85 - step * 0.17
            color: Theme.surface
            border.color: Theme.surface2
            border.width: Units.px(0.7)
            ArtImage { id: small; anchors.fill: parent; anchors.margins: parent.width * 0.12; source: other.visible ? (win.games ? other.row.cover : other.row.logo) || "" : "" }
            Icon { visible: !small.ready; anchors.centerIn: parent; name: win.games ? "gamepad" : other.row.icon || "gamepad"; size: other.width / Units.u * 0.55; color: Theme.dim }
        }
    }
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

    Rectangle { // the glass frame, as wide as the picture needs
        anchors.centerIn: banner
        width: (win.games && banner.ready ? banner.paintedWidth : win.games ? banner.width : banner.height) + Units.px(5)
        height: (win.games && banner.ready ? banner.paintedHeight : banner.height) + Units.px(5)
        radius: Units.px(5)
        color: Theme.surface
        border.color: Theme.surface2
        border.width: Units.px(0.9)
    }
    ArtImage {
        id: banner
        opacity: win.games ? 1 : 0
        anchors.horizontalCenter: parent.horizontalCenter
        y: Units.px(15)
        width: Math.min(parent.width * 0.56, Units.px(76))
        height: bubble.y - y - Units.px(8)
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
            size: banner.height / Units.u * 0.8
        }
    }
    Rectangle { // the bubble's tip
        anchors.horizontalCenter: parent.horizontalCenter
        y: bubble.y - height / 2
        width: Units.px(4)
        height: width
        rotation: 45
        antialiasing: true
        color: Theme.surface
        border.color: Theme.accent
        border.width: Units.px(0.6)
    }
    Rectangle {
        id: bubble
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Units.px(4)
        width: parent.width - Units.px(12)
        height: Units.px(16)
        radius: Units.px(6)
        color: Theme.surface
        border.color: Theme.accent
        border.width: Units.px(0.6)
        Rectangle { // over the tip's lower half and the line across it
            anchors.horizontalCenter: parent.horizontalCenter
            y: 0
            width: Units.px(4.4)
            height: Units.px(3)
            color: parent.color
        }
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

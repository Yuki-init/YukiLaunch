import QtQuick
import Yuki

// Folio, top: the selected folder or game, large and turning, over its name. Display only.
Window {
    id: win
    color: Theme.bg
    readonly property bool games: Nav.view === "games"
    readonly property bool preview: Settings.open && Settings.preview.toString() !== ""

    Wallpaper { anchors.fill: parent; picture: win.preview ? Settings.preview : Config.wallpaperTop }

    Rectangle { // the status row
        width: parent.width
        height: Units.px(9.5)
        color: Qt.alpha(Theme.surface, 0.82)
        Rectangle {
            id: badge
            x: Units.px(2)
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(Units.px(44), place.implicitWidth + Units.px(8))
            height: Units.px(6.6)
            radius: Units.px(1.6)
            color: "#4b9e2a"
            YText {
                id: place
                anchors.centerIn: parent
                width: Math.min(implicitWidth, parent.width - Units.px(4))
                text: !win.games ? "Systems" : (Nav.system.kind === "system" && Nav.system.name.length < 9 ? Nav.system.name.toUpperCase() : Nav.system.fullName) || ""
                size: 4
                color: "#ffffff"
            }
        }
        Row {
            anchors.left: badge.right
            anchors.leftMargin: Units.px(3)
            anchors.verticalCenter: parent.verticalCenter
            spacing: Units.px(1)
            Icon { name: "gamepad"; size: 5; color: Theme.accent; anchors.verticalCenter: parent.verticalCenter }
            YText { text: win.games ? (Nav.gameIndex + 1) + "/" + Nav.gameCount : Nav.system.count || 0; size: 4.4; color: Theme.text; anchors.verticalCenter: parent.verticalCenter }
        }
        Row {
            anchors.right: parent.right
            anchors.rightMargin: Units.px(2.5)
            anchors.verticalCenter: parent.verticalCenter
            spacing: Units.px(2.6)
            Icon { visible: Player.music; name: Player.paused ? "pause" : "music"; size: 4.4; color: Theme.text; anchors.verticalCenter: parent.verticalCenter }
            YText { text: Device.date; size: 4.4; color: Theme.text; anchors.verticalCenter: parent.verticalCenter }
            YText { text: Device.time; size: 4.4; color: Theme.text; anchors.verticalCenter: parent.verticalCenter }
            Rectangle { // battery
                visible: Device.battery >= 0
                anchors.verticalCenter: parent.verticalCenter
                width: Units.px(9)
                height: Units.px(5)
                radius: Units.px(1)
                color: Theme.surface
                border.color: Theme.text
                border.width: Units.px(0.5)
                Rectangle {
                    x: Units.px(0.9)
                    y: x
                    height: parent.height - 2 * y
                    width: (parent.width - 2 * x) * Device.battery / 100
                    color: Device.charging ? "#f0a020" : Device.battery <= 15 ? "#d8433f" : "#35b5d8"
                }
            }
        }
    }

    // The selected one, big. It swings for a while after each selection and then rests, to spare the battery.
    Item {
        id: big
        visible: !Settings.open
        anchors.horizontalCenter: parent.horizontalCenter
        y: Units.px(16)
        width: Units.px(win.games ? 58 : 50)
        height: Units.px(46)
        property real angle: -24
        readonly property var key: [Nav.view, Nav.systemIndex, Nav.gameIndex]
        onKeyChanged: if (visible) swing.restart()
        SequentialAnimation {
            id: swing
            running: true
            loops: 3
            NumberAnimation { target: big; property: "angle"; to: 32; duration: 2200; easing.type: Easing.InOutSine }
            NumberAnimation { target: big; property: "angle"; to: -24; duration: 2200; easing.type: Easing.InOutSine }
        }
        component Turned: Item {
            anchors.fill: parent
            transform: Rotation { origin.x: big.width / 2; origin.y: big.height / 2; axis { x: 0; y: 1; z: 0 } angle: big.angle }
        }
        Repeater { // its thickness: darker copies of the outline behind it
            model: win.games ? 0 : 5
            delegate: Turned {
                required property int index
                x: 0
                Rectangle {
                    x: (index - 5) * Math.sin(big.angle * Math.PI / 180) * Units.px(1.3)
                    y: parent.height * 0.25
                    width: parent.width
                    height: parent.height * 0.73
                    radius: parent.height * 0.06
                    color: Qt.darker(face.base, 1.35 - index * 0.03)
                }
            }
        }
        Turned {
            visible: !win.games
            Folder { id: face; anchors.fill: parent; plain: true }
        }
        Turned {
            visible: win.games
            ArtImage { anchors.fill: parent; source: win.games ? Nav.game.cover || "" : ""; placeholder: Nav.game.name || "" }
        }
    }
    Rectangle { // its name
        visible: !Settings.open
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Units.px(8)
        width: Math.min(parent.width - Units.px(16), Units.px(96))
        height: Units.px(19)
        radius: Units.px(2.4)
        color: Qt.alpha(Theme.surface, 0.88)
        Column {
            anchors.centerIn: parent
            width: parent.width - Units.px(6)
            spacing: Units.px(0.6)
            YText {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: (win.games ? Nav.game.name : Nav.system.fullName) || ""
                size: 5.6
            }
            YText {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                visible: text !== ""
                text: win.games ? [Nav.game.year, Nav.game.developer, Nav.game.playTime].filter(s => s).join("  ·  ")
                                : (Nav.system.count || 0) + (Nav.system.icon === "tools" ? (Nav.system.count === 1 ? " tool" : " tools") : Nav.system.count === 1 ? " game" : " games")
                size: 3.6
                muted: true
            }
        }
    }
    Rectangle { // settings below: what the selected one does
        visible: Settings.open
        anchors.bottom: parent.bottom
        width: parent.width
        height: about.height + Units.px(8)
        color: Qt.alpha(Theme.surface, 0.9)
        Column {
            id: about
            anchors.centerIn: parent
            width: parent.width - Units.px(12)
            spacing: Units.px(1)
            YText { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: Settings.label; size: 6 }
            YText { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; maximumLineCount: 3; text: Settings.description; size: 3.8; muted: true }
        }
    }
    StateOverlay { detail: false }
    LaunchOverlay {}
    Rectangle {
        anchors.fill: parent
        color: Theme.shade
        opacity: Nav.menuOpen ? 0.6 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 120 } }
    }
}

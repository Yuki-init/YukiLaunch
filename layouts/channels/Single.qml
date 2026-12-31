import QtQuick
import Yuki

// Channels: pages of wide tiles like a wall of small televisions, over a curved panel with the time and two round
// buttons. The systems are on a white wall, their games on a black one. A system's tile grows to the whole screen as it
// opens. Places with nothing in them show too.
Window {
    id: win
    color: Theme.bg
    readonly property bool games: Nav.view === "games"
    readonly property bool wide: Units.aspect >= 1.2
    readonly property int columns: wide ? 4 : 3
    readonly property int rows: 3
    readonly property real foot: Units.px(29)
    readonly property color glow: Qt.hsla(Theme.accent.hslHue < 0 ? 0.55 : Theme.accent.hslHue, 0.85, 0.58, 1)
    readonly property color night: "#17191c"
    Component.onCompleted: { Nav.gameHorizontal = false; Nav.pageRows = rows; Nav.toolbarBelow = true }
    readonly property var shortcuts: games ? [] : (Config.store ? ["store"] : []).concat(["search"]) // down from the last row
    readonly property string shortcut: Nav.toolbarIndex < 0 ? "" : shortcuts[Nav.toolbarIndex] || ""
    Binding { target: Nav; property: "toolbar"; value: win.shortcuts }
    Binding { target: Nav; property: "systemColumns"; value: win.columns }
    Binding { target: Nav; property: "gameColumns"; value: win.columns }

    Background { anchors.fill: parent }
    Rectangle { // the games' wall
        anchors.fill: parent
        color: win.night
        opacity: win.games ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 200 } }
    }

    component Wall: PageGrid {
        width: win.width
        y: Units.px(3)
        height: win.height - win.foot - y - Units.px(1)
        columns: win.columns
        rows: win.rows
        side: Units.px(win.wide ? 11 : 9)
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 180 } }
    }
    component Channel: Item { // a tile: its frame, and what is on it
        id: channel
        readonly property bool filled: parent && parent.filled
        readonly property bool current: parent && parent.current && filled && Nav.toolbarIndex < 0
        property bool dark: false
        property color base: Theme.surface
        default property alias content: face.data
        anchors.fill: parent
        Rectangle { // a halo round the selected one
            anchors.fill: frame
            anchors.margins: -Units.px(0.9)
            visible: channel.current
            radius: frame.radius + Units.px(0.9)
            color: Qt.alpha(win.glow, 0.45)
        }
        Rectangle {
            id: frame
            anchors.fill: parent
            anchors.margins: Units.px(0.9)
            radius: Units.px(2.6)
            color: channel.current ? win.glow : channel.dark ? "#4a4e53" : Qt.darker(Theme.surface2, 1.14)
            Rectangle {
                id: face
                anchors.fill: parent
                anchors.margins: Units.px(channel.current ? 0.8 : 0.45)
                radius: frame.radius - anchors.margins
                clip: true
                gradient: Gradient {
                    GradientStop { position: 0; color: channel.filled ? Qt.lighter(channel.base, 1.12) : channel.dark ? "#2c2f33" : Theme.bg }
                    GradientStop { position: 1; color: channel.filled ? channel.base : channel.dark ? "#232629" : Theme.surface2 }
                }
            }
        }
    }

    Wall {
        id: systems
        opacity: win.games ? 0 : 1
        enabled: !win.games
        total: Library.systemCount
        selected: Nav.systemIndex
        onPicked: i => Nav.selectSystem(i)
        onTapped: i => i === Nav.systemIndex ? Nav.openSystem(i) : Nav.selectSystem(i)
        tile: Channel {
            id: s
            readonly property var sys: filled ? (Nav.systems.revision, Nav.systems.get(parent.index)) : ({})
            base: logo.ready || !filled ? Theme.surface : Theme.tile(parent ? parent.index : 0)
            ArtImage { id: logo; anchors.fill: parent; anchors.margins: Units.px(2.4); source: s.sys.logo || "" }
            Icon {
                visible: s.filled && !logo.ready
                anchors.horizontalCenter: parent.horizontalCenter
                y: parent.height * 0.14
                name: s.sys.icon || ""
                color: "#ffffff"
                size: parent.height / Units.u * 0.42
            }
            YText {
                visible: s.filled && !logo.ready
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: parent.height * 0.1
                width: parent.width - Units.px(2)
                horizontalAlignment: Text.AlignHCenter
                text: (s.sys.kind === "system" ? (s.sys.name || "").toUpperCase() : s.sys.fullName) || ""
                size: 3.2
                font.bold: true
                color: "#ffffff"
            }
        }
    }
    Wall {
        id: gamesWall
        opacity: win.games ? 1 : 0
        enabled: win.games
        total: win.games || opacity > 0 ? Nav.gameCount : 0 // no pictures in memory before a system is opened
        selected: Nav.gameIndex
        onPicked: i => Nav.selectGame(i)
        onTapped: i => i === Nav.gameIndex ? Nav.launchGame(i) : Nav.selectGame(i)
        tile: Channel {
            id: g
            dark: true
            readonly property var game: filled ? (Nav.games.revision, Nav.games.get(parent.index)) : ({})
            base: art.ready ? "#101214" : Theme.surface
            ArtImage { // the box is upright and the tile is not: itself, blurred, fills the sides
                anchors.fill: parent
                anchors.margins: Units.px(0.6)
                source: g.game.cover || ""
                fillMode: Image.PreserveAspectCrop
                decodeScale: 0.15
                opacity: 0.45
            }
            ArtImage { id: art; anchors.fill: parent; anchors.margins: Units.px(0.6); source: g.game.cover || "" }
            YText {
                visible: g.filled && !art.ready
                anchors.fill: parent
                anchors.margins: Units.px(1.2)
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                wrapMode: Text.Wrap
                maximumLineCount: 3
                text: g.game.name || ""
                size: 3
                font.bold: true
            }
            Icon {
                visible: g.game.favorite === true
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: Units.px(0.8)
                name: "star"
                color: "#ffcf40"
                size: 3.2
            }
        }
    }

    component Turn: Item { // to the page before or after
        id: turn
        property int dir: 1
        readonly property PageGrid wall: win.games ? gamesWall : systems
        visible: wall.page + dir >= 0 && wall.page + dir < wall.pages
        width: Units.px(9)
        height: Units.px(16)
        x: dir < 0 ? 0 : win.width - width
        y: wall.y + (wall.height - height) / 2
        Image {
            anchors.centerIn: parent
            width: Units.px(4.6)
            height: Units.px(8)
            mirror: turn.dir < 0
            sourceSize: Qt.size(Math.ceil(width * Units.dpr), Math.ceil(height * Units.dpr))
            source: "data:image/svg+xml;utf8," + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 23 40"><path d="M3 3 L20 20 L3 37 Z" fill="' + win.glow
                    + '" stroke="#ffffff" stroke-width="3" stroke-linejoin="round"/></svg>')
            SequentialAnimation on anchors.horizontalCenterOffset { // a few nudges after the page came up, then it rests
                running: turn.visible
                loops: 4
                NumberAnimation { to: turn.dir * Units.px(0.8); duration: 450; easing.type: Easing.InOutSine }
                NumberAnimation { to: 0; duration: 450; easing.type: Easing.InOutSine }
            }
        }
        TapHandler { onTapped: turn.wall.turn(turn.dir) }
    }
    Turn { dir: -1 }
    Turn { dir: 1 }

    // --- the panel: high at the sides, low in the middle, where the time is on the wall
    Item {
        id: panel
        anchors.bottom: parent.bottom
        width: parent.width
        height: win.foot
        readonly property real dip: Units.px(11)
        Image {
            anchors.fill: parent
            sourceSize: Qt.size(Math.ceil(width * Units.dpr), Math.ceil(height * Units.dpr))
            readonly property string curve: {
                const w = Math.max(1, panel.width), t = Units.px(2.5), b = t + panel.dip, a = w * 0.17, c = w * 0.31
                return "M-9 " + t + " H" + a + " C" + (a + c) / 2 + " " + t + " " + (a + c) / 2 + " " + b + " " + c + " " + b
                     + " H" + (w - c) + " C" + (w - (a + c) / 2) + " " + b + " " + (w - (a + c) / 2) + " " + t + " " + (w - a) + " " + t + " H" + (w + 9)
            }
            source: "data:image/svg+xml;utf8," + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ' + Math.max(1, panel.width) + ' ' + panel.height + '"><defs><linearGradient id="g" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="'
                    + Qt.lighter(Theme.surface2, 1.1) + '"/><stop offset="1" stop-color="' + Qt.darker(Theme.surface2, 1.06) + '"/></linearGradient></defs><path d="' + curve + ' V' + (panel.height + 9) + ' H-9 Z" fill="url(#g)" stroke="'
                    + win.glow + '" stroke-width="' + Units.px(0.6) + '"/></svg>')
        }
        Clock {
            anchors.horizontalCenter: parent.horizontalCenter
            y: Units.px(3)
            size: Units.px(7.4)
            visible: !win.games
        }
        YText {
            anchors.horizontalCenter: parent.horizontalCenter
            y: Units.px(4)
            visible: win.games
            text: (Nav.gameCount ? Nav.gameIndex + 1 : 0) + " / " + Nav.gameCount
            size: 4.6
            color: "#d6dade"
        }
        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            y: panel.dip + Units.px(4)
            width: parent.width - 2 * Units.px(24)
            YText {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: (win.games ? Nav.game.name : Nav.system.fullName) || ""
                size: 4.4
                font.bold: true
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: Math.round(Units.u * 3.1)
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: Units.px(2)
                YText {
                    anchors.verticalCenter: parent.verticalCenter
                    text: win.games ? [Nav.game.year, Nav.game.developer].filter(s => s).join("  ·  ") || Nav.system.fullName || ""
                                    : Device.date + "  ·  " + (Nav.system.count || 0) + (Nav.system.count === 1 ? " game" : " games")
                    size: 3
                    color: Theme.dim
                }
                Icon { visible: Player.music; anchors.verticalCenter: parent.verticalCenter; name: Player.paused ? "pause" : "music"; size: 3; color: Theme.dim }
                Battery { visible: Device.battery >= 0; anchors.verticalCenter: parent.verticalCenter }
            }
        }
        component Round: Rectangle { // a glass button, with the pad's button for it
            id: button
            property string icon
            property string key
            property bool current: false
            signal tapped()
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: Units.px(1)
            width: Units.px(15)
            height: width
            radius: width / 2
            color: win.glow
            scale: current ? 1.12 : 1
            Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutBack } }
            Rectangle {
                anchors.fill: parent
                anchors.margins: Units.px(0.8)
                radius: width / 2
                gradient: Gradient {
                    GradientStop { position: 0; color: press.pressed || button.current ? Theme.selection : Theme.surface }
                    GradientStop { position: 1; color: Theme.surface2 }
                }
                Icon { anchors.centerIn: parent; name: button.icon; size: 7; color: Theme.dim }
            }
            Rectangle {
                visible: button.key !== ""
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.verticalCenter: parent.bottom
                anchors.verticalCenterOffset: -Units.px(0.6)
                width: glyph.width
                height: glyph.height
                radius: height / 2
                color: Theme.surface
                ButtonGlyph { id: glyph; label: Input.labels[button.key] || "?" }
            }
            TapHandler { id: press; onTapped: button.tapped() }
        }
        Round {
            x: Units.px(4)
            icon: win.games ? "back" : "yuki"
            key: win.games ? "back" : "menu"
            onTapped: Nav.action(win.games ? "back" : "menu")
        }
        Rectangle { // the store, small beside the button
            visible: Config.store && !win.games
            x: Units.px(19.2)
            anchors.bottom: parent.bottom
            anchors.bottomMargin: Units.px(2.2)
            width: Units.px(7.4)
            height: width
            radius: width / 2
            color: win.shortcut === "store" ? Theme.selection : "transparent"
            border.color: win.glow
            border.width: win.shortcut === "store" ? Units.px(0.8) : 0
            Icon { anchors.centerIn: parent; name: "store"; color: Theme.accent; size: 5 }
            TapHandler { onTapped: Nav.run("store") }
        }
        Round {
            anchors.right: parent.right
            anchors.rightMargin: Units.px(4)
            icon: win.games ? "menu" : "search"
            key: win.games ? "menu" : ""
            current: win.shortcut === "search"
            onTapped: win.games ? Nav.action("menu") : Nav.run("search")
        }
    }

    Rectangle { // a tile growing to the whole screen, or shrinking back
        id: zoom
        property real t: 0
        property rect from: Qt.rect(0, 0, 1, 1)
        visible: t > 0 && t < 1
        x: from.x * (1 - t)
        y: from.y * (1 - t)
        width: from.width + (win.width - from.width) * t
        height: from.height + (win.height - from.height) * t
        radius: Units.px(2.6) * (1 - t)
        color: win.night
        border.color: win.glow
        border.width: Units.px(0.8) * (1 - t)
        opacity: 1 - Math.max(0, t - 0.7) / 0.3
        NumberAnimation on t { id: grow; running: false; duration: 280; easing.type: Easing.InOutQuad }
    }
    onGamesChanged: {
        const r = systems.placeOf(Nav.systemIndex)
        zoom.from = Qt.rect(r.x, r.y + systems.y, r.width, r.height)
        grow.from = games ? 0 : 1
        grow.to = games ? 1 : 0
        grow.restart()
    }
    StateOverlay {}
    MenuOverlay {}
    Toast {}
    LaunchOverlay {}
}

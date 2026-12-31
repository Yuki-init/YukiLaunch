import QtQuick
import Yuki

// Pocket, bottom: the touch screen as pages of glossy square tiles, five by three, with dots for the pages over them
// and a row of shortcuts under them. Systems and then their games. Tap to select, tap again to open.
Window {
    id: win
    color: Theme.bg
    readonly property bool games: Nav.view === "games"
    readonly property color glow: Qt.hsla(Theme.accent.hslHue < 0 ? 0.52 : Theme.accent.hslHue, 0.8, 0.5, 1)
    Component.onCompleted: { Nav.gameHorizontal = false; Nav.systemColumns = 5; Nav.gameColumns = 5; Nav.pageRows = 3; Nav.toolbarBelow = true }

    Background { anchors.fill: parent }
    Item {
        id: head
        width: parent.width
        height: Units.px(11)
        Item {
            visible: win.games
            width: Units.px(13)
            height: parent.height
            Icon { anchors.centerIn: parent; name: "back"; size: 5; color: Theme.accent }
            TapHandler { onTapped: Nav.action("back") }
        }
        Row { // the pages; a count where there are too many for dots
            anchors.centerIn: parent
            visible: win.pages.pages > 1 && win.pages.pages <= 16
            spacing: Units.px(1.5)
            Repeater {
                model: win.pages.pages <= 16 ? win.pages.pages : 0
                Rectangle {
                    required property int index
                    anchors.verticalCenter: parent.verticalCenter
                    width: Units.px(index === win.pages.page ? 2.4 : 1.5)
                    height: width
                    radius: Units.px(0.4)
                    color: index === win.pages.page ? win.glow : Theme.dim
                    opacity: index === win.pages.page ? 1 : 0.5
                }
            }
        }
        YText {
            anchors.right: parent.right
            anchors.rightMargin: Units.px(4)
            anchors.verticalCenter: parent.verticalCenter
            text: win.games ? (Nav.gameCount ? Nav.gameIndex + 1 : 0) + " / " + Nav.gameCount : (Nav.systemIndex + 1) + " / " + Library.systemCount
            size: 3.1
            muted: true
        }
    }

    component Pages: PageGrid {
        width: win.width
        anchors.top: head.bottom
        anchors.bottom: dock.top
        anchors.bottomMargin: Units.px(1)
        columns: 5
        rows: 3
        side: Units.px(9)
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
    }
    component Tile: Item { // a glass frame round a white tile
        id: tile
        readonly property bool filled: parent && parent.filled
        readonly property bool current: parent && parent.current && filled && Nav.toolbarIndex < 0
        property url picture
        property string icon: "gamepad"
        property string label
        property color tint: Theme.accent
        property bool star: false
        Rectangle {
            id: glass
            anchors.centerIn: parent
            width: Math.min(tile.parent ? tile.parent.width : 0, tile.parent ? tile.parent.height : 0) - Units.px(1.4)
            height: width
            radius: width * 0.17
            color: tile.current ? win.glow : Qt.alpha(Theme.surface2, tile.filled ? 1 : 0.45)
            border.color: tile.current ? Qt.lighter(win.glow, 1.5) : Theme.surface
            border.width: Units.px(0.5)
            Rectangle {
                visible: tile.filled
                anchors.fill: parent
                anchors.margins: parent.width * 0.08
                radius: width * 0.12
                gradient: Gradient {
                    GradientStop { position: 0; color: Qt.lighter(Theme.surface, 1.1) }
                    GradientStop { position: 0.55; color: Theme.surface }
                    GradientStop { position: 1; color: Qt.darker(Theme.surface, 1.1) }
                }
                ArtImage { id: art; anchors.fill: parent; anchors.margins: parent.width * 0.05; source: tile.picture }
                Icon {
                    visible: !art.ready
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: parent.height * 0.1
                    name: tile.icon
                    color: tile.tint
                    size: parent.height / Units.u * 0.44
                }
                YText {
                    visible: !art.ready
                    x: Units.px(0.6)
                    width: parent.width - 2 * x
                    y: parent.height * 0.56
                    height: parent.height * 0.4
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    text: tile.label
                    size: 2.4
                }
            }
            Icon { visible: tile.star; anchors.right: parent.right; anchors.top: parent.top; name: "star"; color: "#f2b705"; size: 4 }
        }
        anchors.fill: parent
        scale: current ? 1.07 : 1
        Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutBack } }
    }

    readonly property PageGrid pages: games ? gamePages : systemPages
    Pages {
        id: systemPages
        opacity: win.games ? 0 : 1
        enabled: !win.games
        total: Library.systemCount
        selected: Nav.systemIndex
        onPicked: i => Nav.selectSystem(i)
        onTapped: i => i === Nav.systemIndex ? Nav.openSystem(i) : Nav.selectSystem(i)
        tile: Tile {
            readonly property var sys: filled ? (Nav.systems.revision, Nav.systems.get(parent.index)) : ({})
            picture: sys.logo || ""
            icon: sys.icon || ""
            label: (sys.kind === "system" ? (sys.name || "").toUpperCase() : sys.fullName) || ""
            tint: sys.kind === "favorites" ? Theme.favorite : Theme.accent
        }
    }
    Pages {
        id: gamePages
        opacity: win.games ? 1 : 0
        enabled: win.games
        total: win.games || opacity > 0 ? Nav.gameCount : 0 // no pictures in memory before a system is opened
        selected: Nav.gameIndex
        onPicked: i => Nav.selectGame(i)
        onTapped: i => i === Nav.gameIndex ? Nav.launchGame(i) : Nav.selectGame(i)
        tile: Tile {
            readonly property var game: filled ? (Nav.games.revision, Nav.games.get(parent.index)) : ({})
            picture: game.cover || ""
            label: game.name || ""
            tint: Theme.dim
            star: game.favorite === true
        }
    }

    component Turn: Item { // a big arrow to the page beside
        id: turn
        property int dir: 1
        visible: win.pages.page + dir >= 0 && win.pages.page + dir < win.pages.pages
        width: Units.px(9)
        height: Units.px(20)
        x: dir < 0 ? 0 : win.width - width
        y: win.pages.y + (win.pages.height - height) / 2
        Image {
            anchors.centerIn: parent
            width: Units.px(7)
            height: Units.px(15)
            mirror: turn.dir < 0
            sourceSize: Qt.size(Math.ceil(width * Units.dpr), Math.ceil(height * Units.dpr))
            source: "data:image/svg+xml;utf8," + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 28 60"><path d="M4 5 L24 30 L4 55 Z" fill="' + Theme.surface
                    + '" stroke="' + win.glow + '" stroke-width="3" stroke-linejoin="round"/></svg>')
        }
        TapHandler { onTapped: win.pages.turn(turn.dir) }
    }
    Turn { dir: -1 }
    Turn { dir: 1 }

    Row { // shortcuts, each in a colour of its own, and the menu in the corner
        id: dock
        readonly property var shortcuts: [["list:favorites", "star", "#d99a00"], ["list:recent", "clock", "#1d9a78"], ["search", "search", "#d9731a"]].concat(Config.store ? [["store", "store", "#d23c46"]] : [],
            Media.kinds.map(k => ["media:" + k.id, k.icon, { music: "#c94a93", video: "#cc4444" }[k.id] || "#3579cc"]), [["settings", "sliders", "#6a5ac0"]])
        Binding { target: Nav; property: "toolbar"; value: dock.shortcuts.map(s => s[0]) }
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Units.px(1.5)
        x: Units.px(9)
        height: Units.px(12)
        spacing: Math.min(Units.px(3.4), Math.floor((win.width - Units.px(30) - keys.count * Units.px(10)) / Math.max(1, keys.count - 1))) // clear of the corner
        Repeater {
            id: keys
            model: dock.shortcuts
            delegate: Item {
                id: shortcut
                required property var modelData
                required property int index
                readonly property bool current: Nav.toolbarIndex === index
                width: Units.px(10)
                height: dock.height
                scale: current ? 1.12 : 1
                Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutBack } }
                Rectangle { // the selected one glows as the tiles do
                    visible: shortcut.current
                    anchors.centerIn: parent
                    width: Units.px(11.4)
                    height: width
                    radius: Units.px(3.2)
                    color: win.glow
                }
                Rectangle {
                    anchors.centerIn: parent
                    width: Units.px(9.4)
                    height: width
                    radius: Units.px(2.4)
                    color: touch.pressed ? Theme.selection : Theme.surface
                    border.color: shortcut.modelData[2]
                    border.width: Units.px(0.8)
                    Icon { anchors.centerIn: parent; name: shortcut.modelData[1]; color: shortcut.modelData[2]; size: 5.6 }
                }
                TapHandler { id: touch; onTapped: Nav.run(shortcut.modelData[0]) }
            }
        }
    }
    Rectangle { // the corner button
        x: parent.width - width * 0.74
        y: parent.height - height * 0.6
        width: Units.px(25)
        height: width
        radius: width / 2
        color: corner.pressed ? Theme.selection : Theme.surface
        border.color: Theme.surface2
        border.width: Units.px(0.6)
        Column {
            x: Units.px(4)
            y: Units.px(2.4)
            width: Units.px(12)
            spacing: Units.px(0.2)
            Icon { anchors.horizontalCenter: parent.horizontalCenter; name: "menu"; size: 4.8; color: Theme.accent }
            ButtonGlyph { anchors.horizontalCenter: parent.horizontalCenter; label: Input.labels.menu || "?" }
        }
        TapHandler { id: corner; onTapped: Nav.action("menu") }
    }
    StateOverlay {}
    MenuOverlay {}
    Toast {}
    LaunchOverlay {}
}

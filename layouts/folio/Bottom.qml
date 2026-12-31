import QtQuick
import Yuki

// Folio, bottom: the touch screen. Shortcuts along the top, tiles that run sideways, and two wide buttons.
Window {
    id: win
    color: Theme.bg
    readonly property bool games: Nav.view === "games"
    Component.onCompleted: Nav.gameHorizontal = false
    Binding { target: Nav; property: "tileRows"; value: Config.tileRows }
    Binding { target: Nav; property: "pageSize"; value: Config.tileRows * (tiles.item ? tiles.item.columns : 3) }

    Wallpaper { anchors.fill: parent; picture: Config.wallpaperBottom; lower: true }
    Loader { // a fresh one for each view, so that neither keeps its pictures in memory for nothing
        id: tiles
        anchors.top: toolbar.bottom
        anchors.bottom: buttons.top
        width: parent.width
        sourceComponent: win.games ? gameTiles : systemTiles
    }
    Component { id: systemTiles; Tiles {} }
    Component { id: gameTiles; Tiles { games: true } }
    Toolbar { id: toolbar; width: parent.width }

    Row {
        id: buttons
        anchors.bottom: parent.bottom
        width: parent.width
        height: Units.px(12)
        component Wide: Rectangle {
            id: wide
            property string text
            signal tapped
            height: buttons.height
            color: Qt.alpha(press.pressed ? Theme.selection : Theme.surface2, 0.9)
            border.color: Qt.alpha(Theme.dim, 0.35)
            border.width: Units.px(0.3)
            YText { anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - Units.px(2)); text: wide.text; size: 5 }
            TapHandler { id: press; onTapped: wide.tapped() }
        }
        Wide { width: parent.width * 0.33; text: win.games ? "Back" : "Menu"; onTapped: Nav.action(win.games ? "back" : "menu") }
        Wide { visible: win.games; width: parent.width * 0.22; text: "Menu"; onTapped: Nav.action("menu") }
        Wide {
            width: parent.width * (win.games ? 0.45 : 0.67)
            text: win.games ? "Start" : "Open"
            onTapped: win.games ? Nav.launchGame(Nav.gameIndex) : Nav.openSystem(Nav.systemIndex)
        }
    }
    StateOverlay {}
    MenuOverlay { settingsPage: SettingsSheet {} }
    Toast {}
    LaunchOverlay {}
}

import QtQuick
import Yuki

// Pocket, bottom: the touch screen as a grid of icons, systems and then their games. Tap to select, tap again to open.
Window {
    id: win
    color: Theme.bg
    readonly property bool games: Nav.view === "games"
    Component.onCompleted: Nav.gameHorizontal = false
    Binding { target: Nav; property: "systemColumns"; value: systems.columns }
    Binding { target: Nav; property: "gameColumns"; value: gamesGrid.columns }
    Binding { target: Nav; property: "pageSize"; value: gamesGrid.columns * gamesGrid.rows }

    Background { anchors.fill: parent }
    Rectangle {
        id: headBar
        width: parent.width
        height: Units.px(11)
        color: Theme.surface
        Item {
            id: back
            visible: win.games
            width: visible ? Units.px(11) : Units.px(3.5)
            height: parent.height
            Icon { anchors.centerIn: parent; name: "back"; size: 5 }
            TapHandler { onTapped: Nav.action("back") }
        }
        YText {
            anchors.left: back.right
            anchors.right: count.left
            anchors.rightMargin: Units.px(2)
            anchors.verticalCenter: parent.verticalCenter
            text: win.games ? Nav.system.fullName || "" : "Systems"
            size: 4
            font.bold: true
        }
        YText {
            id: count
            anchors.right: parent.right
            anchors.rightMargin: Units.px(3)
            anchors.verticalCenter: parent.verticalCenter
            text: win.games ? (Nav.gameCount ? Nav.gameIndex + 1 : 0) + " / " + Nav.gameCount : (Nav.systemIndex + 1) + " / " + Library.systemCount
            size: 3.1
            muted: true
        }
    }

    component Icons: GridView {
        id: grid
        property int columns: 5
        property int selected
        readonly property int rows: Math.max(1, Math.round(height / cellWidth))
        anchors.fill: parent
        anchors.topMargin: headBar.height + Units.px(2)
        anchors.bottomMargin: Units.px(11)
        anchors.leftMargin: Units.px(3)
        anchors.rightMargin: Units.px(3)
        cellWidth: Math.floor(width / columns)
        cellHeight: Math.floor(height / rows)
        clip: true
        currentIndex: selected
        boundsBehavior: Flickable.StopAtBounds
        snapMode: GridView.SnapToRow
        highlightRangeMode: GridView.ApplyRange
        preferredHighlightBegin: 0
        preferredHighlightEnd: height
        highlightMoveDuration: 120
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
        Component.onCompleted: positionViewAtIndex(currentIndex, GridView.Contain)
    }
    component Cell: Item {
        id: cell
        property bool current: false
        property url picture
        property string icon: "gamepad"
        property string label
        property color tint: Theme.accent
        width: GridView.view ? GridView.view.cellWidth : 0
        height: GridView.view ? GridView.view.cellHeight : 0
        Rectangle {
            anchors.fill: parent
            anchors.margins: Units.px(1)
            radius: Units.px(3)
            color: cell.current ? Theme.surface2 : Theme.surface
            border.color: cell.current ? Theme.accent : "transparent"
            border.width: Units.px(0.7)
            ArtImage {
                id: art
                anchors.fill: parent
                anchors.margins: Units.px(1.6)
                source: cell.picture
            }
            Icon {
                visible: !art.ready
                anchors.horizontalCenter: parent.horizontalCenter
                y: parent.height * 0.14
                name: cell.icon
                color: cell.tint
                size: parent.height / Units.u * 0.42
            }
            YText {
                visible: !art.ready
                x: Units.px(1)
                width: parent.width - 2 * x
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Units.px(1.2)
                height: parent.height * 0.34
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                wrapMode: Text.Wrap
                maximumLineCount: 2
                text: cell.label
                size: 2.5
            }
        }
    }

    Icons {
        id: systems
        opacity: win.games ? 0 : 1
        enabled: !win.games
        model: Nav.systems
        selected: Nav.systemIndex
        delegate: Cell {
            required property int index
            required property string name
            required property string fullName
            required property string logo
            required property string kind
            required icon
            current: index === Nav.systemIndex
            picture: logo
            label: kind === "system" ? name.toUpperCase() : fullName
            tint: kind === "favorites" ? Theme.favorite : Theme.accent
            TapHandler { onTapped: index === Nav.systemIndex ? Nav.openSystem(index) : Nav.selectSystem(index) }
        }
    }
    Icons {
        id: gamesGrid
        opacity: win.games ? 1 : 0
        enabled: win.games
        model: Nav.games
        selected: Nav.gameIndex
        delegate: Cell {
            id: g
            required property int index
            required property string name
            required property url cover
            required property bool favorite
            current: index === Nav.gameIndex
            picture: cover
            label: name
            tint: Theme.dim
            Icon {
                visible: g.favorite
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: Units.px(1.6)
                name: "star"
                color: Theme.favorite
                size: 2.6
            }
            TapHandler { onTapped: g.index === Nav.gameIndex ? Nav.launchGame(g.index) : Nav.selectGame(g.index) }
        }
    }
    HintBar {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: Units.px(2)
        hints: win.games ? [{ key: "accept", text: "Launch" }, { key: "back", text: "Back" },
                            { key: "favorite", text: Nav.game.favorite ? "Unfavorite" : "Favorite" }, { key: "menu", text: "Menu" }]
                         : [{ key: "accept", text: "Open" }, { key: "menu", text: "Menu" }]
    }
    StateOverlay {}
    MenuOverlay {}
    Toast {}
    LaunchOverlay {}
}

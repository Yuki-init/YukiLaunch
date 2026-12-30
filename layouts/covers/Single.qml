import QtQuick
import Yuki

// Cover grid: a system's games as box art. The systems page is the built-in one. Left, right, up and down move by one
// cover, L1/R1 by a page, L2/R2 change the system.
Window {
    id: win
    color: Theme.bg
    Component.onCompleted: { Nav.systemColumns = 1; Nav.gameHorizontal = false }
    readonly property real margin: Units.px(4)
    readonly property bool games: Nav.view === "games"

    Background { anchors.fill: parent; inGames: win.games; backdrop: win.games ? (Nav.game.shot || "") : "" }
    SystemsPage {
        anchors.fill: parent
        opacity: win.games ? 0 : 1
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
    }
    Loader { // nothing of the grid is held in memory before a system is opened
        anchors.fill: parent
        active: win.games || item !== null
        opacity: win.games ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
        sourceComponent: Item {
            Icon {
                id: sysIcon
                x: win.margin
                anchors.verticalCenter: title.verticalCenter
                name: Nav.system.icon || "gamepad"
                color: Nav.system.kind === "favorites" ? Theme.favorite : Theme.accent
                size: 5
            }
            YText {
                id: title
                anchors.left: sysIcon.right
                anchors.leftMargin: Units.px(2)
                anchors.right: status.left
                anchors.rightMargin: Units.px(2)
                y: Units.px(3)
                text: Nav.system.fullName || ""
                size: 4.2
                font.bold: true
            }
            StatusBar {
                id: status
                anchors.right: parent.right
                anchors.rightMargin: win.margin
                anchors.verticalCenter: title.verticalCenter
            }

            GridView {
                id: grid
                // as many covers across as fit at about 26 units, at least three
                readonly property int columns: Math.max(3, Math.floor(width / Units.px(26)))
                readonly property int rows: Math.max(1, Math.round(height / (cellWidth * 1.25)))
                x: win.margin
                width: parent.width - 2 * win.margin
                anchors.top: title.bottom
                anchors.topMargin: Units.px(3)
                anchors.bottom: info.top
                anchors.bottomMargin: Units.px(1)
                cellWidth: Math.floor(width / columns)
                cellHeight: Math.floor(height / rows)
                clip: true
                model: Nav.games
                currentIndex: Nav.gameIndex
                boundsBehavior: Flickable.StopAtBounds
                highlightFollowsCurrentItem: false
                cacheBuffer: 0
                Binding { target: Nav; property: "gameColumns"; value: grid.columns; when: win.games }
                Binding { target: Nav; property: "pageSize"; value: grid.columns * grid.rows; when: win.games }
                // whole rows only: the selected row scrolls in from the nearest edge
                function show(animated) {
                    const row = Math.floor(Nav.gameIndex / columns), first = Math.round(target / cellHeight)
                    const f = row < first ? row : row >= first + rows ? row - rows + 1 : first
                    slide.enabled = animated
                    target = Math.max(0, f * cellHeight)
                }
                property real target: 0
                contentY: target
                Behavior on contentY { id: slide; NumberAnimation { duration: 130; easing.type: Easing.OutCubic } }
                onMovementEnded: { target = Math.round(contentY / cellHeight) * cellHeight; contentY = Qt.binding(() => target) }
                onCellHeightChanged: show(false)
                onColumnsChanged: show(false)
                Component.onCompleted: show(false)
                Connections {
                    target: Nav
                    function onGameIndexChanged() { grid.show(true) }
                    function onSystemIndexChanged() { grid.show(false) }
                }

                delegate: Item {
                    id: cell
                    required property int index
                    required property string name
                    required property bool favorite
                    required property url cover
                    readonly property bool current: index === Nav.gameIndex
                    width: grid.cellWidth
                    height: grid.cellHeight
                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: Units.px(0.7)
                        radius: Units.px(Theme.radius)
                        color: cell.current ? Theme.selection : "transparent"
                        border.color: cell.current ? Theme.accent : "transparent"
                        border.width: Units.px(0.4)
                    }
                    ArtImage {
                        id: art
                        anchors.fill: parent
                        anchors.margins: Units.px(cell.current ? 1.5 : 2.2)
                        source: cell.cover
                        placeholder: cell.name
                        radius: Units.px(Theme.radius)
                        opacity: cell.current ? 1 : 0.85
                    }
                    Rectangle {
                        visible: cell.favorite
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: Units.px(1.4)
                        width: Units.px(4.4)
                        height: width
                        radius: width / 2
                        color: Theme.surface
                        Icon { anchors.centerIn: parent; name: "star"; color: Theme.favorite; size: 3 }
                    }
                    TapHandler { onTapped: cell.current ? Nav.launchGame(cell.index) : Nav.selectGame(cell.index) }
                }
            }

            Item {
                id: info
                x: win.margin
                width: parent.width - 2 * win.margin
                height: Units.px(9.5)
                anchors.bottom: hints.top
                YText {
                    id: gameName
                    width: parent.width - count.width - Units.px(3)
                    text: Nav.game.name || ""
                    size: 4.2
                    font.bold: true
                }
                YText {
                    id: count
                    anchors.right: parent.right
                    anchors.verticalCenter: gameName.verticalCenter
                    text: (Nav.gameCount ? Nav.gameIndex + 1 : 0) + "/" + Nav.gameCount
                    size: 3
                    muted: true
                }
                YText {
                    anchors.top: gameName.bottom
                    width: parent.width
                    text: [Nav.game.year, Nav.game.developer, Nav.game.genre,
                           Nav.system.kind !== "system" ? Nav.game.systemName : ""].filter(s => s).join("  ·  ")
                    size: 3
                    muted: true
                }
            }
            HintBar {
                id: hints
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.margins: Units.px(2)
                hints: [{ key: "accept", text: "Launch" }, { key: "back", text: "Back" },
                        { key: "favorite", text: Nav.game.favorite ? "Unfavorite" : "Favorite" }, { key: "menu", text: "Menu" }]
            }
        }
    }
    StateOverlay {}
    MenuOverlay {}
    Toast {}
    LaunchOverlay {}
}

import QtQuick
import Yuki

// Channels: the systems as pages of rounded tiles, with the time under them. The pages turn sideways; the arrows and
// the dots show where there is more. A system's games are the built-in page.
Window {
    id: win
    color: Theme.bg
    readonly property bool games: Nav.view === "games"
    readonly property int columns: Units.aspect >= 1.2 ? 4 : 3
    readonly property int rows: 3
    readonly property int perPage: columns * rows
    readonly property int pages: Math.max(1, Math.ceil(Library.systemCount / perPage))
    readonly property int page: Math.floor(Nav.systemIndex / perPage)
    readonly property real foot: Units.px(24)
    Component.onCompleted: { Nav.gameColumns = 1; Nav.gameHorizontal = false }
    Binding { target: Nav; property: "systemColumns"; value: win.columns }

    Background { anchors.fill: parent; inGames: win.games; backdrop: win.games ? (Nav.game.shot || "") : "" }

    Item {
        anchors.fill: parent
        opacity: win.games ? 0 : 1
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }

        Item {
            id: board
            readonly property real side: Units.px(8)
            width: parent.width
            height: parent.height - win.foot
            readonly property real cellW: (width - 2 * side) / win.columns
            readonly property real cellH: (height - Units.px(5)) / win.rows
            clip: true
            Item {
                x: -win.page * board.width
                Behavior on x { NumberAnimation { duration: 260; easing.type: Easing.OutCubic } }
                Repeater {
                    model: Nav.systems
                    delegate: Item {
                        id: cell
                        required property int index
                        required property string name
                        required property string fullName
                        required property string logo
                        required property string icon
                        required property string kind
                        readonly property int slot: index % win.perPage
                        readonly property bool current: index === Nav.systemIndex
                        x: Math.floor(index / win.perPage) * board.width + board.side + (slot % win.columns) * board.cellW
                        y: Units.px(4) + Math.floor(slot / win.columns) * board.cellH
                        width: board.cellW
                        height: board.cellH
                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: Units.px(1.2)
                            radius: Units.px(4)
                            color: cell.current ? Theme.surface2 : Theme.surface
                            border.color: cell.current ? Theme.accent : Theme.surface2
                            border.width: Units.px(cell.current ? 0.7 : 0.3)
                            scale: cell.current ? 1.04 : 1
                            Behavior on scale { NumberAnimation { duration: 120 } }
                            ArtImage {
                                id: art
                                anchors.fill: parent
                                anchors.margins: Units.px(2.5)
                                source: cell.logo
                            }
                            Column {
                                visible: !art.ready
                                anchors.centerIn: parent
                                width: parent.width - Units.px(3)
                                spacing: Units.px(1)
                                Icon {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    name: cell.icon
                                    color: cell.kind === "favorites" ? Theme.favorite : Theme.accent
                                    size: 9
                                }
                                YText {
                                    width: parent.width
                                    horizontalAlignment: Text.AlignHCenter
                                    text: cell.kind === "system" ? cell.name.toUpperCase() : cell.fullName
                                    size: 2.9
                                    font.bold: true
                                }
                            }
                        }
                        TapHandler { onTapped: cell.current ? Nav.openSystem(cell.index) : Nav.selectSystem(cell.index) }
                    }
                }
            }
            component Turn: Item { // to the page before or after
                id: turn
                property int to
                visible: to >= 0 && to < win.pages
                width: board.side
                height: board.height
                Icon {
                    anchors.centerIn: parent
                    name: "back"
                    color: Theme.accent
                    size: 5
                    rotation: turn.to > win.page ? 180 : 0
                }
                TapHandler { onTapped: Nav.selectSystem(Math.min(turn.to * win.perPage, Library.systemCount - 1)) }
            }
            Turn { to: win.page - 1 }
            Turn { to: win.page + 1; anchors.right: parent.right }
        }

        Rectangle { // the selected system and the time
            anchors.bottom: parent.bottom
            width: parent.width
            height: win.foot
            color: Theme.bg2
            Rectangle { width: parent.width; height: Units.px(0.4); color: Theme.accent; opacity: 0.6 }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                y: Units.px(2)
                visible: win.pages > 1
                spacing: Units.px(1.4)
                Repeater {
                    model: win.pages
                    Rectangle {
                        required property int index
                        width: Units.px(1.5)
                        height: width
                        radius: width / 2
                        color: index === win.page ? Theme.accent : Theme.surface2
                    }
                }
            }
            YText {
                anchors.horizontalCenter: parent.horizontalCenter
                y: Units.px(4.6)
                width: parent.width - 2 * Units.px(Units.aspect >= 1.2 ? 26 : 24)
                horizontalAlignment: Text.AlignHCenter
                text: Nav.system.fullName || ""
                size: 4.4
                font.bold: true
            }
            YText {
                anchors.horizontalCenter: parent.horizontalCenter
                y: Units.px(10.4)
                text: (Nav.system.count || 0) + (Nav.system.count === 1 ? " game" : " games")
                size: 3
                muted: true
            }
            StatusBar {
                anchors.right: parent.right
                anchors.rightMargin: Units.px(4)
                y: Units.aspect >= 1.2 ? Units.px(5) : Units.px(16) // no room beside the name on a square screen
            }
            HintBar {
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.leftMargin: Units.px(3)
                anchors.bottomMargin: Units.px(1)
                hints: [{ key: "accept", text: "Open" }, { key: "menu", text: "Menu" }]
            }
        }
    }
    Loader {
        anchors.fill: parent
        active: win.games || item !== null
        sourceComponent: GamesPage {}
        opacity: win.games ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
    }
    StateOverlay {}
    MenuOverlay {}
    Toast {}
    LaunchOverlay {}
}

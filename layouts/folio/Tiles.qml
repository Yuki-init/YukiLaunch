import QtQuick
import Yuki

// Systems as folders or games as framed pictures, in one to three rows that run off both edges.
// Tap to select, tap again to open; swipe to look further along.
Item {
    id: root
    property bool games: false
    readonly property int rows: Config.tileRows
    readonly property int selected: games ? Nav.gameIndex : Nav.systemIndex
    readonly property int columns: Math.max(1, Math.floor(width / grid.cellWidth))
    readonly property bool bubble: rows === 1
    function select(i) { games ? Nav.selectGame(i) : Nav.selectSystem(i) }
    function activate(i) { games ? Nav.launchGame(i) : Nav.openSystem(i) }

    Repeater { // places with nothing in them, after the last tile
        readonly property int last: Math.ceil(grid.count / root.rows) * root.rows
        readonly property int screenful: Math.ceil(root.width / grid.cellWidth) * root.rows
        model: Math.max(last, screenful) - grid.count
        delegate: Rectangle {
            required property int index
            readonly property int at: grid.count + index
            x: grid.x - grid.contentX + Math.floor(at / root.rows) * grid.cellWidth + grid.cellHeight * 0.07
            y: grid.y + at % root.rows * grid.cellHeight + grid.cellHeight * 0.07
            width: grid.cellHeight * 0.86
            height: width
            radius: height * 0.14
            color: Qt.alpha(Theme.surface2, 0.3)
            border.color: Qt.alpha(Theme.dim, 0.22)
            border.width: Math.max(1, Units.px(0.4))
        }
    }
    GridView {
        id: grid
        anchors.fill: parent
        anchors.topMargin: Units.px(root.bubble ? 19 : 2.5)
        anchors.bottomMargin: Units.px(root.bubble ? 4 : 1.5)
        flow: GridView.FlowTopToBottom
        cellHeight: Math.floor(height / root.rows)
        cellWidth: cellHeight
        leftMargin: Units.px(12)
        rightMargin: Units.px(12)
        model: root.games ? Nav.games : Nav.systems
        currentIndex: root.selected
        boundsBehavior: Flickable.DragOverBounds
        highlightFollowsCurrentItem: true
        highlightMoveDuration: 160
        highlightRangeMode: GridView.ApplyRange
        preferredHighlightBegin: Units.px(12)
        preferredHighlightEnd: width - Units.px(12)
        cacheBuffer: cellWidth * 2
        Component.onCompleted: positionViewAtIndex(currentIndex, GridView.Contain)
        onCellWidthChanged: Qt.callLater(() => positionViewAtIndex(currentIndex, GridView.Contain))
        delegate: Item {
            id: cell
            required property int index
            required property var model
            readonly property bool current: index === root.selected
            width: grid.cellWidth
            height: grid.cellHeight
            z: current ? 1 : 0
            Item {
                id: body
                anchors.fill: parent
                anchors.margins: grid.cellHeight * 0.07
                scale: tap.pressed ? 0.95 : 1
                Folder {
                    visible: !root.games
                    anchors.fill: parent
                    label: root.games ? "" : cell.model.name.toUpperCase()
                    logo: root.games ? "" : cell.model.logo
                    icon: root.games || cell.model.kind === "system" && cell.model.name !== "tools" ? "" : cell.model.icon
                }
                Loader {
                    anchors.fill: parent
                    active: root.games
                    sourceComponent: Rectangle {
                        radius: height * 0.14
                        color: Theme.surface2
                        border.color: Qt.darker(Theme.surface2, 1.12)
                        border.width: Math.max(1, Units.px(0.3))
                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: parent.height * 0.1
                            color: Theme.surface
                            clip: true
                            YText { // no picture: its name
                                visible: !art.ready
                                anchors.fill: parent
                                anchors.margins: parent.height * 0.06
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                wrapMode: Text.Wrap
                                maximumLineCount: 4
                                text: cell.model.name
                                size: Math.max(2.4, parent.height / Units.u * 0.13)
                            }
                            ArtImage { id: art; anchors.fill: parent; source: cell.model.cover; fillMode: Image.PreserveAspectCrop }
                        }
                        Icon {
                            visible: cell.model.favorite
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: Units.px(0.6)
                            name: "star"
                            color: "#f2b705"
                            size: parent.height / Units.u * 0.2
                        }
                    }
                }
                Brackets {
                    visible: cell.current && Nav.toolbarIndex < 0
                    arm: Math.max(Units.px(3.4), parent.height * 0.17)
                    thick: arm * 0.34
                }
            }
            TapHandler { id: tap; onTapped: cell.current ? root.activate(cell.index) : root.select(cell.index) }
        }
    }

    // One row: the name in a bubble, with a line down to its tile
    Item {
        id: name
        readonly property Item target: grid.currentItem
        readonly property real at: target ? Math.max(Units.px(8), Math.min(root.width - Units.px(8), target.x + target.width / 2 - grid.contentX)) : root.width / 2
        visible: root.bubble && target !== null
        anchors.fill: parent
        Rectangle {
            x: name.at - width / 2
            y: balloon.y + balloon.height - Units.px(1)
            width: Units.px(0.8)
            height: grid.y + Units.px(3) - y
            color: Theme.surface
        }
        Rectangle {
            id: balloon
            x: Math.max(Units.px(3), Math.min(root.width - width - Units.px(3), name.at - width / 2))
            y: Units.px(2.5)
            width: Math.min(root.width - Units.px(6), Math.max(Units.px(40), text.implicitWidth + Units.px(10)))
            height: Units.px(12)
            radius: Units.px(4)
            color: Theme.surface
            YText {
                id: text
                anchors.centerIn: parent
                width: Math.min(implicitWidth, parent.width - Units.px(6))
                text: (root.games ? Nav.game.name : Nav.system.fullName) || ""
                size: 5
            }
        }
    }

    component Arrow: Rectangle {
        id: arrow
        property int dir: 1
        visible: dir < 0 ? !grid.atXBeginning : !grid.atXEnd
        anchors.verticalCenter: grid.verticalCenter
        x: dir < 0 ? -width / 2 : root.width - width / 2
        width: Units.px(20)
        height: width
        radius: width / 2
        color: Qt.alpha(Theme.surface, push.pressed ? 0.95 : 0.75)
        Icon {
            anchors.verticalCenter: parent.verticalCenter
            x: arrow.dir < 0 ? parent.width / 2 + Units.px(1.6) : parent.width / 2 - width - Units.px(1.6)
            name: "back"
            mirror: arrow.dir > 0
            color: Theme.accent
            size: 5.4
        }
        // a screenful along, less one column to keep one's place
        MouseArea { id: push; anchors.fill: parent; onClicked: root.select(Math.max(0, Math.min(grid.count - 1, root.selected + arrow.dir * root.rows * Math.max(1, root.columns - 1)))) }
    }
    Arrow { dir: -1 }
    Arrow { dir: 1 }
}

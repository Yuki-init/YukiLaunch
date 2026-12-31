import QtQuick

// The game list. Gamepad: the selection stays centred. Touch: flick, tap to select, tap again to launch.
ListView {
    id: list
    property bool touch: false
    readonly property bool collection: Nav.system.kind !== undefined && Nav.system.kind !== "system"
    readonly property real rowH: Units.px(touch ? 10.5 : 7.4)

    model: Nav.games
    currentIndex: Nav.gameIndex
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    highlightRangeMode: ListView.ApplyRange
    preferredHighlightBegin: height / 2 - rowH / 2
    preferredHighlightEnd: height / 2 + rowH / 2
    highlightMoveDuration: 110
    highlightMoveVelocity: -1
    highlightResizeDuration: 0
    highlight: Rectangle {
        color: list.touch ? Theme.selection : Theme.surface
        radius: Units.px(Theme.radius)
        border.color: Theme.accent
        border.width: list.touch ? 0 : Units.px(0.5)
    }
    onHeightChanged: Nav.pageSize = Math.max(1, Math.floor(height / rowH) - 1)
    Component.onCompleted: positionViewAtIndex(currentIndex, ListView.Center)

    delegate: Item {
        id: row
        required property int index
        required property string name
        required property bool favorite
        required property string systemName
        readonly property bool current: ListView.isCurrentItem
        width: ListView.view.width
        height: list.rowH

        Icon {
            id: star
            visible: row.favorite
            anchors.left: parent.left
            anchors.leftMargin: Units.px(2)
            anchors.verticalCenter: parent.verticalCenter
            name: "star"
            color: Theme.favorite
            size: list.touch ? 3.6 : 3
        }
        YText {
            anchors.left: row.favorite ? star.right : parent.left
            anchors.leftMargin: Units.px(row.favorite ? 1.5 : 2.5)
            anchors.right: sys.left
            anchors.rightMargin: Units.px(1.5)
            anchors.verticalCenter: parent.verticalCenter
            text: row.name
            size: list.touch ? 4.4 : 3.8
            color: !row.current ? Theme.row : list.touch ? Theme.text : Theme.accent
            font.bold: row.current && list.touch
        }
        YText {
            id: sys
            anchors.right: parent.right
            anchors.rightMargin: Units.px(2.5)
            anchors.verticalCenter: parent.verticalCenter
            visible: list.collection
            width: list.collection ? Math.min(Math.ceil(full.width) + 2, row.width * 0.35) : 0
            text: row.systemName
            size: 2.8
            muted: true
            TextMetrics { id: full; font: sys.font; text: sys.text } // implicitWidth changes with the width
        }
        TapHandler {
            onTapped: row.index === Nav.gameIndex ? Nav.launchGame(row.index) : Nav.selectGame(row.index)
        }
    }
}

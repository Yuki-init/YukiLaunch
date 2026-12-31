import QtQuick

// Pages of tiles that turn sideways, with a strip of the pages beside in view at the edges. Every place on a page is
// there, taken or not. The layout brings the tile, which finds its place in its parent: index, filled and current.
// Only the page in view and those beside it are in memory. Nav.pageRows has the navigation to go with it.
ListView {
    id: root
    property Component tile
    property int columns: 4
    property int rows: 3
    property int total: 0
    property int selected: 0
    property real side: Units.px(8)          // what shows of the pages beside
    signal picked(int index)                 // swiped or stepped to another page
    signal tapped(int index)
    readonly property int perPage: columns * rows
    readonly property int page: Math.floor(selected / perPage)
    readonly property int pages: Math.max(1, Math.ceil(total / perPage))
    readonly property real cellWidth: Math.floor((width - 2 * side) / columns)
    readonly property real cellHeight: Math.floor(height / rows)
    readonly property real edge: Math.round((width - cellWidth * columns) / 2)
    function turn(dir) { if (page + dir >= 0 && page + dir < pages) picked(Math.min((page + dir) * perPage, total - 1)) }
    // where a tile of the page in view is, for what a layout draws over it
    function placeOf(i) { return Qt.rect(edge + i % columns * cellWidth, Math.floor(i % perPage / columns) * cellHeight, cellWidth, cellHeight) }

    orientation: ListView.Horizontal
    clip: true
    model: pages
    currentIndex: page
    boundsBehavior: Flickable.DragOverBounds
    snapMode: ListView.SnapOneItem
    highlightRangeMode: ListView.StrictlyEnforceRange
    preferredHighlightBegin: edge
    preferredHighlightEnd: edge + cellWidth * columns
    highlightMoveDuration: 260
    highlightMoveVelocity: -1
    cacheBuffer: 0
    Component.onCompleted: positionViewAtIndex(page, ListView.SnapPosition)
    onMovementEnded: if (currentIndex !== page) picked(Math.min(currentIndex * perPage, total - 1))
    delegate: Item {
        id: sheet
        required property int index
        width: root.cellWidth * root.columns
        height: root.height
        opacity: index === root.page ? 1 : 0.45
        Behavior on opacity { NumberAnimation { duration: root.highlightMoveDuration } }
        Repeater {
            model: root.perPage
            delegate: Loader {
                id: place
                required property int modelData
                readonly property int index: sheet.index * root.perPage + modelData
                readonly property bool filled: index < root.total
                readonly property bool current: index === root.selected
                x: modelData % root.columns * root.cellWidth
                y: Math.floor(modelData / root.columns) * root.cellHeight
                z: current ? 1 : 0
                width: root.cellWidth
                height: root.cellHeight
                sourceComponent: root.tile
                TapHandler { enabled: place.filled; onTapped: root.tapped(place.index) }
            }
        }
    }
}

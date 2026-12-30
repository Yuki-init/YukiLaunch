import QtQuick

// Music, Videos or Photos (Media) over any layout: folders and files as a list, photos as a grid.
Rectangle {
    id: page
    color: Theme.bg
    readonly property real margin: Units.px(4)
    readonly property bool photos: Media.kind === "photo"
    MouseArea { anchors.fill: parent } // keeps taps from reaching the page under it

    Item {
        id: header
        x: page.margin
        width: parent.width - 2 * page.margin
        height: Units.px(13)
        Item {
            id: back
            anchors.verticalCenter: parent.verticalCenter
            width: Units.px(6)
            height: Units.px(10)
            Icon { anchors.verticalCenter: parent.verticalCenter; name: "back"; color: Theme.dim; size: 4.4 }
            TapHandler { onTapped: Nav.action("back") }
        }
        YText {
            anchors.left: back.right
            anchors.right: status.left
            anchors.rightMargin: Units.px(2)
            anchors.verticalCenter: parent.verticalCenter
            text: Media.title
            size: 4.6
            font.bold: true
        }
        StatusBar {
            id: status
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    GridView {
        id: grid
        readonly property int columns: page.photos ? Math.max(3, Math.floor(width / Units.px(28))) : 1
        x: page.margin
        width: parent.width - 2 * page.margin
        anchors.top: header.bottom
        anchors.bottom: now.top
        anchors.bottomMargin: Units.px(1)
        clip: true
        model: Media.rows
        currentIndex: Media.index
        boundsBehavior: Flickable.StopAtBounds
        cellWidth: Math.floor(width / columns)
        cellHeight: page.photos ? Math.floor(cellWidth * 0.8) : Units.px(9.5)
        highlightRangeMode: GridView.ApplyRange
        preferredHighlightBegin: cellHeight * 0.5
        preferredHighlightEnd: height - cellHeight * 0.5
        highlightMoveDuration: 110
        Binding { target: Media; property: "columns"; value: grid.columns }
        Binding { target: Media; property: "pageSize"; value: Math.max(1, Math.floor(grid.height / grid.cellHeight)) * grid.columns }
        delegate: Item {
            id: cell
            required property int index
            required property var modelData
            readonly property bool current: index === Media.index
            readonly property bool playing: Player.music && Player.file === modelData.path
            width: grid.cellWidth
            height: grid.cellHeight
            Rectangle {
                anchors.fill: parent
                anchors.margins: page.photos ? Units.px(0.6) : 0
                radius: Units.px(Theme.radius)
                color: cell.current ? Theme.selection : page.photos ? Theme.surface : "transparent"
                border.color: cell.current ? Theme.accent : "transparent"
                border.width: Units.px(page.photos ? 0.5 : 0.3)
            }
            ArtImage {
                id: pic
                x: Units.px(page.photos ? 1.3 : 1.2)
                anchors.verticalCenter: page.photos && !ready ? undefined : parent.verticalCenter
                width: page.photos ? parent.width - 2 * x : Units.px(7.6)
                height: page.photos ? parent.height - 2 * x : width
                source: cell.modelData.picture
            }
            Icon {
                visible: !pic.ready
                x: page.photos ? (cell.width - width) / 2 : pic.x + (pic.width - width) / 2
                y: page.photos ? cell.height * 0.24 : (cell.height - height) / 2
                name: cell.playing ? (Player.paused ? "pause" : "play") : cell.modelData.icon
                color: cell.playing || cell.modelData.type !== "file" ? Theme.accent : Theme.dim
                size: page.photos ? 8 : 4.6
            }
            YText {
                visible: !page.photos || cell.modelData.type === "folder"
                x: page.photos ? Units.px(2) : Units.px(10.5)
                width: parent.width - x - Units.px(2)
                y: page.photos ? cell.height * 0.68 : (cell.height - height) / 2
                horizontalAlignment: page.photos ? Text.AlignHCenter : Text.AlignLeft
                text: cell.modelData.name
                size: page.photos ? 3 : 3.8
                font.bold: cell.current || cell.playing
                color: cell.playing ? Theme.accent : cell.current ? Theme.text : Theme.row
            }
            TapHandler { onTapped: cell.current || cell.modelData.type === "folder" ? Media.activate(cell.index) : Media.select(cell.index) }
        }
    }
    YText {
        anchors.centerIn: grid
        visible: Media.rows.length === 0
        text: "Nothing here"
        size: 4
        muted: true
    }
    NowPlaying {
        id: now
        x: page.margin
        width: parent.width - 2 * page.margin
        anchors.bottom: hints.top
        anchors.bottomMargin: Units.px(0.6)
    }
    HintBar {
        id: hints
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: Units.px(2)
        hints: [{ key: "accept", text: Media.kind === "photo" ? "Open" : "Play" }]
            .concat(Player.music ? [{ key: "favorite", text: Player.paused ? "Resume" : "Pause" }, { key: "nextSystem", text: "Track" }] : [])
            .concat([{ key: "back", text: "Back" }])
    }
}

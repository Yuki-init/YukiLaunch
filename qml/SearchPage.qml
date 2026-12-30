import QtQuick

// Find a game (Search): the keyboard on the left, what matches on the right. The keys go by the alphabet, as on
// consoles: with a d-pad that is quicker to find than QWERTY.
Rectangle {
    id: page
    color: Theme.bg
    readonly property real margin: Units.px(4)
    readonly property real keyW: Math.min(Units.px(8.6), (width * 0.44) / 6)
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
            TapHandler { onTapped: Search.onResults ? (Nav.action("back"), Nav.action("back")) : Nav.action("back") }
        }
        Rectangle {
            anchors.left: back.right
            anchors.right: status.left
            anchors.rightMargin: Units.px(3)
            anchors.verticalCenter: parent.verticalCenter
            height: Units.px(9)
            radius: Units.px(Theme.radius)
            color: Theme.surface
            border.color: Search.onResults ? Theme.surface2 : Theme.accent
            border.width: Units.px(0.3)
            YText {
                x: Units.px(3)
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                elide: Text.ElideLeft
                text: Search.query === "" ? "Find a game" : Search.query.replace(/ $/, "\u00a0") + "|"
                muted: Search.query === ""
                size: 4
            }
        }
        StatusBar {
            id: status
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    Item {
        id: board
        x: page.margin
        anchors.top: header.bottom
        anchors.bottom: hints.top
        width: page.keyW * 6
        readonly property real rowH: Math.min(height / 7, Units.px(11))
        Repeater {
            model: Search.keys
            delegate: Item {
                id: k
                required property int index
                required property string modelData
                readonly property bool wide: index >= 36
                readonly property bool current: index === Search.key && !Search.onResults
                x: wide ? (index - 36) * 2 * page.keyW : (index % 6) * page.keyW
                y: (wide ? 6 : Math.floor(index / 6)) * board.rowH
                width: page.keyW * (wide ? 2 : 1)
                height: board.rowH
                Rectangle {
                    anchors.fill: parent
                    anchors.margins: Units.px(0.4)
                    radius: Units.px(Theme.radius)
                    color: k.current ? Theme.selection : Theme.surface
                    border.color: k.current ? Theme.accent : "transparent"
                    border.width: Units.px(0.3)
                    YText {
                        anchors.centerIn: parent
                        text: k.wide ? k.modelData.charAt(0).toUpperCase() + k.modelData.slice(1) : k.modelData.toUpperCase()
                        size: k.wide ? 3 : 4
                        font.bold: k.current
                        color: k.current ? Theme.text : Theme.row
                    }
                }
                TapHandler { onTapped: Search.press(k.index) }
            }
        }
    }

    YText {
        id: count
        anchors.left: board.right
        anchors.leftMargin: Units.px(4)
        anchors.right: parent.right
        anchors.rightMargin: page.margin
        anchors.top: header.bottom
        text: Search.query === "" ? "" : Search.total === 0 ? "No game has that in its name"
              : Search.total === 1 ? "1 game" : Search.total + " games"
        size: 3
        muted: true
    }
    ListView {
        id: list
        readonly property real rowH: Units.px(10)
        anchors.left: count.left
        anchors.right: count.right
        anchors.top: count.bottom
        anchors.topMargin: Units.px(1)
        anchors.bottom: hints.top
        clip: true
        model: Search.results
        currentIndex: Search.index
        boundsBehavior: Flickable.StopAtBounds
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: rowH
        preferredHighlightEnd: Math.max(rowH, height - rowH)
        highlightMoveDuration: 110
        highlightMoveVelocity: -1
        onHeightChanged: Search.pageSize = Math.max(1, Math.floor(height / rowH) - 1)
        delegate: Rectangle {
            id: row
            required property int index
            required property var modelData
            readonly property bool current: index === Search.index && Search.onResults
            width: ListView.view.width
            height: list.rowH
            radius: Units.px(Theme.radius)
            color: current ? Theme.selection : "transparent"
            border.color: current ? Theme.accent : "transparent"
            border.width: Units.px(0.3)
            ArtImage {
                id: art
                x: Units.px(1)
                anchors.verticalCenter: parent.verticalCenter
                width: Units.px(8)
                height: width
                source: row.modelData.cover
            }
            Icon { anchors.centerIn: art; visible: !art.ready; name: "gamepad"; color: Theme.dim; size: 4 }
            Column {
                anchors.left: art.right
                anchors.leftMargin: Units.px(2)
                anchors.right: star.visible ? star.left : parent.right
                anchors.rightMargin: Units.px(1.5)
                anchors.verticalCenter: parent.verticalCenter
                YText {
                    width: parent.width
                    text: row.modelData.name
                    size: 3.6
                    font.bold: row.current
                    color: row.current ? Theme.text : Theme.row
                }
                YText { width: parent.width; text: row.modelData.systemName; size: 2.7; muted: true }
            }
            Icon {
                id: star
                visible: row.modelData.favorite
                anchors.right: parent.right
                anchors.rightMargin: Units.px(1.5)
                anchors.verticalCenter: parent.verticalCenter
                name: "star"
                color: Theme.favorite
                size: 3
            }
            TapHandler { onTapped: Search.activate(row.index) }
        }
    }
    HintBar {
        id: hints
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: Units.px(2)
        hints: Search.onResults
            ? [{ key: "accept", text: "Launch" }, { key: "favorite", text: "Show in list" }, { key: "back", text: "Keyboard" }]
            : [{ key: "accept", text: "Type" }].concat(Input.gamepad ? [{ key: "favorite", text: "Delete" }] : [])
              .concat([{ key: "pageDown", text: "Results" }, { key: "back", text: "Close" }])
    }
}

import QtQuick

// The game store (Store) over any layout: connecting to RomM, its platforms, their games and the downloads.
Rectangle {
    id: page
    color: Theme.bg
    readonly property real margin: Units.px(4)
    readonly property bool sideBySide: Units.aspect >= 1.2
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
            id: title
            anchors.left: back.right
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, header.width - back.width - count.width - status.width - Units.px(5))
            text: Store.title
            size: 4.6
            font.bold: true
        }
        YText {
            id: count
            anchors.left: title.right
            anchors.leftMargin: Units.px(1.4)
            anchors.verticalCenter: parent.verticalCenter
            text: Store.page === "games" && Store.count > 0 ? (Store.index + 1) + " / " + Store.count : ""
            size: 3.1
            muted: true
        }
        StatusBar {
            id: status
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    Loader {
        id: body
        x: page.margin
        width: parent.width - 2 * page.margin
        anchors.top: header.bottom
        anchors.bottom: hints.top
        anchors.bottomMargin: Units.px(1)
        visible: Store.error === "" || Store.page === "address"
        sourceComponent: ({ address: typing, search: typing, pair: pairing, home: places, games: games })[Store.page] || null
    }

    Component {
        id: typing
        Item {
            id: t
            Rectangle {
                id: field
                width: parent.width
                height: Units.px(9)
                radius: Units.px(Theme.radius)
                color: Theme.surface
                border.color: Theme.accent
                border.width: Units.px(0.3)
                YText {
                    x: Units.px(3)
                    width: parent.width - 2 * x
                    anchors.verticalCenter: parent.verticalCenter
                    elide: Text.ElideLeft
                    text: Store.text === "" ? (Store.page === "address" ? "Address" : "Name") : Store.text.replace(/ $/, "\u00a0") + "|"
                    muted: Store.text === ""
                    size: 4
                }
            }
            Keyboard {
                id: board
                anchors.top: field.bottom
                anchors.topMargin: Units.px(2)
                anchors.bottom: parent.bottom
                keyW: Math.min(Units.px(8.6), t.width * 0.56 / 6)
                keys: Store.keys
                current: Store.busy ? -1 : Store.key
                opacity: Store.busy ? 0.5 : 1
                onPressed: key => Store.press(key)
            }
            YText {
                anchors.left: board.right
                anchors.leftMargin: Units.px(4)
                anchors.right: parent.right
                anchors.top: board.top
                text: Store.busy ? "Looking for RomM…" : Store.error !== "" ? Store.error : Store.note
                color: Store.error !== "" && !Store.busy ? Theme.danger : Theme.dim
                size: 3.4
                wrapMode: Text.WordWrap
                lineHeight: 1.08
            }
        }
    }

    Component {
        id: pairing
        Item {
            id: p
            Image {
                id: qr
                visible: Store.qr != ""
                width: visible ? Math.min(p.width * 0.42, p.height * 0.86) : 0
                height: width
                y: (p.height - height) / 2
                source: Store.qr
                sourceSize: Qt.size(width, height)
                smooth: false
            }
            Column {
                anchors.left: qr.right
                anchors.leftMargin: qr.visible ? Units.px(5) : 0
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                spacing: Units.px(2)
                YText { width: parent.width; wrapMode: Text.WordWrap; size: 3.4; muted: true
                        text: (qr.visible ? "Scan this with a phone that is signed in to RomM, or open" : "Where you are signed in to RomM, open") }
                YText { width: parent.width; wrapMode: Text.WrapAnywhere; size: 3.6; color: Theme.accent; text: Store.approveAt }
                YText { width: parent.width; size: 3.4; muted: true; text: "and enter this code:" }
                YText { width: parent.width; size: 8; font.bold: true; fontSizeMode: Text.HorizontalFit; text: Store.code }
                YText { width: parent.width; size: 3; muted: true; wrapMode: Text.WordWrap; text: Store.note; visible: text !== "" }
            }
        }
    }

    Component {
        id: places
        Item {
            ListView {
                id: placeList
                readonly property real rowH: Units.px(9.5)
                width: parent.width
                anchors.top: parent.top
                anchors.bottom: note.visible ? note.top : parent.bottom
                anchors.bottomMargin: note.visible ? Units.px(1) : 0
                clip: true
                model: Store.places
                currentIndex: Store.index
                boundsBehavior: Flickable.StopAtBounds
                highlightRangeMode: ListView.ApplyRange
                preferredHighlightBegin: rowH
                preferredHighlightEnd: Math.max(rowH, height - rowH)
                highlightMoveDuration: 110
                highlightMoveVelocity: -1
                Binding { target: Store; property: "pageSize"; value: Math.max(1, Math.floor(placeList.height / placeList.rowH) - 1) }
                delegate: Rectangle {
                    id: place
                    required property int index
                    required property var modelData
                    readonly property bool current: index === Store.index
                    width: ListView.view.width
                    height: placeList.rowH
                    radius: Units.px(Theme.radius)
                    color: current ? Theme.selection : "transparent"
                    border.color: current ? Theme.accent : "transparent"
                    border.width: Units.px(0.3)
                    Icon { id: mark; x: Units.px(2.4); anchors.verticalCenter: parent.verticalCenter; name: place.modelData.icon; color: Theme.accent; size: 4.6 }
                    YText {
                        anchors.left: mark.right
                        anchors.leftMargin: Units.px(2.6)
                        anchors.right: n.left
                        anchors.rightMargin: Units.px(2)
                        anchors.verticalCenter: parent.verticalCenter
                        text: place.modelData.name
                        size: 3.8
                        font.bold: place.current
                        color: place.current ? Theme.text : Theme.row
                    }
                    YText {
                        id: n
                        anchors.right: parent.right
                        anchors.rightMargin: Units.px(2.4)
                        anchors.verticalCenter: parent.verticalCenter
                        text: place.modelData.count >= 0 ? place.modelData.count : ""
                        size: 3.2
                        muted: true
                    }
                    TapHandler { onTapped: Store.activate(place.index) }
                }
            }
            YText {
                id: note
                width: parent.width
                anchors.bottom: parent.bottom
                visible: text !== ""
                text: Store.note
                size: 2.8
                muted: true
                maximumLineCount: 2
                wrapMode: Text.WordWrap
            }
        }
    }

    Component {
        id: games
        Item {
            id: g
            ListView {
                id: list
                readonly property real rowH: Units.px(10)
                width: page.sideBySide ? Math.floor(g.width * 0.52) : g.width
                height: page.sideBySide ? g.height : g.height * 0.52
                y: g.height - height
                clip: true
                model: Store.games
                currentIndex: Store.index
                boundsBehavior: Flickable.StopAtBounds
                highlightRangeMode: ListView.ApplyRange
                preferredHighlightBegin: rowH
                preferredHighlightEnd: Math.max(rowH, height - rowH)
                highlightMoveDuration: 110
                highlightMoveVelocity: -1
                Binding { target: Store; property: "pageSize"; value: Math.max(1, Math.floor(list.height / list.rowH) - 1) }
                onMovementEnded: { // dragged: the rows in view are the ones to load
                    const i = indexAt(1, contentY + height / 2)
                    if (i >= 0) Store.select(i)
                }
                delegate: Rectangle {
                    id: row
                    required property int index
                    required property string name
                    required property string sub
                    required property string cover
                    required property string status
                    required property real progress
                    readonly property bool current: index === Store.index
                    width: ListView.view.width
                    height: list.rowH
                    radius: Units.px(Theme.radius)
                    color: current ? Theme.selection : "transparent"
                    border.color: current ? Theme.accent : "transparent"
                    border.width: Units.px(0.3)
                    opacity: status === "unavailable" ? 0.5 : 1
                    ArtImage {
                        id: thumb
                        x: Units.px(1)
                        anchors.verticalCenter: parent.verticalCenter
                        width: Units.px(8)
                        height: width
                        source: row.cover
                    }
                    Icon { anchors.centerIn: thumb; visible: !thumb.ready; name: "gamepad"; color: Theme.dim; size: 4 }
                    Column {
                        anchors.left: thumb.right
                        anchors.leftMargin: Units.px(2)
                        anchors.right: state.left
                        anchors.rightMargin: Units.px(1.5)
                        anchors.verticalCenter: parent.verticalCenter
                        YText { width: parent.width; text: row.name || "…"; size: 3.6; font.bold: row.current; color: row.current ? Theme.text : Theme.row }
                        YText { width: parent.width; text: row.sub; size: 2.7; muted: true }
                    }
                    Item {
                        id: state
                        anchors.right: parent.right
                        anchors.rightMargin: Units.px(1.5)
                        anchors.verticalCenter: parent.verticalCenter
                        width: row.status === "none" || row.status === "" || row.status === "unavailable" ? 0 : Units.px(7)
                        height: parent.height
                        Icon {
                            anchors.centerIn: parent
                            visible: row.status === "library" || row.status === "queued"
                            name: row.status === "library" ? "play" : "clock"
                            color: Theme.accent
                            size: 3.2
                        }
                        YText {
                            anchors.centerIn: parent
                            visible: row.status === "downloading" || row.status === "failed"
                            text: row.status === "failed" ? "!" : Math.floor(row.progress * 100) + "%"
                            size: 3
                            font.bold: true
                            color: row.status === "failed" ? Theme.danger : Theme.accent
                        }
                    }
                    TapHandler { onTapped: row.current ? Store.activate(row.index) : Store.select(row.index) }
                }
            }
            StoreDetails {
                x: page.sideBySide ? list.width + Units.px(4) : 0
                width: g.width - x
                height: page.sideBySide ? g.height : g.height - list.height - Units.px(3)
                horizontal: !page.sideBySide
                showDescription: page.sideBySide
            }
        }
    }

    YText { // loading, or what went wrong
        anchors.centerIn: body
        width: body.width * 0.8
        visible: Store.page !== "address" && Store.page !== "pair" && (Store.error !== "" || Store.busy)
        text: Store.busy ? "Loading…" : Store.error
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        size: 4
        muted: true
    }

    HintBar {
        id: hints
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: Units.px(2)
        hints: Store.question === "" ? Store.hints : []
    }

    Rectangle { // a question first
        anchors.fill: parent
        visible: Store.question !== ""
        color: Theme.shade
        MouseArea { anchors.fill: parent }
        Rectangle {
            anchors.centerIn: parent
            width: Math.min(parent.width * 0.86, Units.px(76))
            height: ask.height + Units.px(8)
            radius: Units.px(Theme.radius * 1.5)
            color: Theme.surface
            border.color: Theme.surface2
            border.width: Units.px(0.3)
            Column {
                id: ask
                anchors.centerIn: parent
                width: parent.width - Units.px(8)
                spacing: Units.px(2)
                YText { width: parent.width; text: Store.question; size: 3.8; wrapMode: Text.WordWrap }
                HintBar { hints: Store.question !== "" ? Store.hints : [] }
            }
        }
    }
}

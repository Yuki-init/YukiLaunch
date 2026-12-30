import QtQuick

// The settings menu (Settings: pages, rows and values). One list on every screen shape; what the selected row does
// is under it, or on the top screen where there are two. Pad: up/down select, left/right change, confirm opens the
// choices. Touch: tap a row.
Rectangle {
    id: page
    color: Theme.bg
    readonly property real margin: Units.px(4)
    MouseArea { anchors.fill: parent } // keeps taps from reaching the page under it

    Item {
        id: header
        x: page.margin
        width: parent.width - 2 * page.margin
        height: Units.px(13)
        Item { // a bigger touch target than the icon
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
            text: Settings.title
            size: 4.6
            font.bold: true
            elide: Text.ElideMiddle
        }
        StatusBar {
            id: status
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    ListView {
        id: list
        readonly property real rowH: Units.px(9)
        x: page.margin
        width: parent.width - 2 * page.margin
        anchors.top: header.bottom
        anchors.bottom: about.top
        anchors.bottomMargin: Units.px(1.5)
        clip: true
        model: Settings.rows
        currentIndex: Settings.index
        boundsBehavior: Flickable.StopAtBounds
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: rowH
        preferredHighlightEnd: Math.max(rowH, height - rowH)
        highlightMoveDuration: 110
        highlightMoveVelocity: -1
        highlightResizeDuration: 0
        highlight: Rectangle {
            color: Theme.selection
            radius: Units.px(Theme.radius)
            border.color: Theme.accent
            border.width: Units.px(0.3)
        }
        onHeightChanged: Settings.pageSize = Math.max(1, Math.floor(height / rowH) - 1)
        Component.onCompleted: positionViewAtIndex(currentIndex, ListView.Contain)

        delegate: Item {
            id: row
            required property int index
            required property string label
            required property string value
            required property string kind
            required property bool on
            required property bool changed
            readonly property bool current: ListView.isCurrentItem
            width: ListView.view.width
            height: list.rowH

            YText {
                anchors.left: parent.left
                anchors.leftMargin: Units.px(2.5)
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, row.width - right.width - Units.px(7))
                text: row.label
                size: 3.8
                color: row.current ? Theme.text : Qt.tint(Theme.dim, "#30ffffff")
                font.bold: row.current
            }
            Row {
                id: right
                anchors.right: parent.right
                anchors.rightMargin: Units.px(2.5)
                anchors.verticalCenter: parent.verticalCenter
                spacing: Units.px(1.6)
                Rectangle { // changed from the default
                    visible: row.changed
                    anchors.verticalCenter: parent.verticalCenter
                    width: Units.px(1.2)
                    height: width
                    radius: width / 2
                    color: Theme.accent
                }
                YText {
                    visible: text !== "" && row.kind !== "toggle"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, row.width * 0.46)
                    text: row.value
                    size: 3.5
                    color: row.current && row.kind !== "info" ? Theme.accent : Theme.dim
                    elide: row.kind === "folder" ? Text.ElideLeft : Text.ElideRight
                }
                Rectangle { // the switch
                    visible: row.kind === "toggle"
                    anchors.verticalCenter: parent.verticalCenter
                    width: Units.px(8)
                    height: Units.px(4.6)
                    radius: height / 2
                    color: row.on ? Theme.accent : Theme.surface2
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        x: row.on ? parent.width - width - Units.px(0.6) : Units.px(0.6)
                        width: parent.height - Units.px(1.2)
                        height: width
                        radius: height / 2
                        color: row.on ? Theme.bg : Theme.dim
                        Behavior on x { NumberAnimation { duration: 110 } }
                    }
                }
                Rectangle { // the choice in use
                    visible: row.kind === "option" && row.on
                    anchors.verticalCenter: parent.verticalCenter
                    width: Units.px(2.4)
                    height: width
                    radius: width / 2
                    color: Theme.accent
                }
                Icon { // there is more behind this row
                    visible: row.kind === "page" || row.kind === "choice" || row.kind === "folder"
                    anchors.verticalCenter: parent.verticalCenter
                    name: "back"
                    mirror: true
                    color: Theme.dim
                    size: 2.8
                }
            }
            TapHandler { onTapped: Settings.activate(row.index) }
        }
    }

    Item { // what the selected row does
        id: about
        x: page.margin
        width: parent.width - 2 * page.margin
        height: Nav.dual ? 0 : Units.px(10)
        anchors.bottom: hints.top
        anchors.bottomMargin: Units.px(1)
        visible: !Nav.dual
        Rectangle { width: parent.width; height: Units.px(0.3); color: Theme.surface2 }
        YText {
            anchors.fill: parent
            anchors.topMargin: Units.px(1.4)
            anchors.leftMargin: Units.px(2.5)
            anchors.rightMargin: Units.px(2.5)
            text: Settings.description
            size: 3.2
            muted: true
            wrapMode: Text.Wrap
            maximumLineCount: 2
        }
    }

    HintBar {
        id: hints
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: Units.px(Nav.dual ? 2.5 : 3)
        hints: (Settings.acceptHint ? [{ key: "accept", text: Settings.acceptHint }] : [])
            .concat([{ key: "back", text: "Back" }])
            .concat(Settings.resettable ? [{ key: "favorite", text: "Default" }] : [])
    }
}

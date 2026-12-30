import QtQuick
import Yuki

// The settings as a sheet over the tiles: a heading and a wide button for each, with short choices side by side.
Item {
    id: root
    Rectangle { anchors.fill: parent; color: "#59000000" }
    MouseArea { anchors.fill: parent; onClicked: Nav.action("back") }
    Rectangle {
        id: sheet
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width - Units.px(24)
        height: parent.height
        color: Theme.surface
        MouseArea { anchors.fill: parent }
        ListView {
            id: list
            anchors.fill: parent
            anchors.leftMargin: Units.px(8)
            anchors.rightMargin: Units.px(8)
            model: Settings.rows
            currentIndex: Settings.index
            boundsBehavior: Flickable.StopAtBounds
            highlightRangeMode: ListView.ApplyRange
            preferredHighlightBegin: Units.px(14)
            preferredHighlightEnd: height - Units.px(10)
            highlightMoveDuration: 140
            highlightMoveVelocity: -1
            cacheBuffer: height
            header: YText {
                width: list.width
                height: Units.px(14)
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: Text.AlignHCenter
                text: Settings.title
                size: 4.6
                font.bold: true
                elide: Text.ElideMiddle
            }
            footer: Item { width: 1; height: Units.px(5) }
            onHeightChanged: Settings.pageSize = 4
            delegate: Item {
                id: row
                required property int index
                required property string label
                required property string value
                required property string kind
                required property bool on
                required property bool changed
                required property var choices
                required property int choice
                readonly property bool current: index === Settings.index
                readonly property var parts: kind === "toggle" ? ["Off", "On"]
                    : kind === "choice" && choices.length > 1 && choices.length <= 5 && choices.join("").length <= 18 ? choices : []
                readonly property bool headed: parts.length > 0 || kind === "choice" || kind === "folder"
                width: list.width
                height: button.y + button.height + Units.px(headed ? 5 : 3)
                YText {
                    id: head
                    visible: row.headed
                    x: Units.px(1)
                    width: parent.width
                    height: visible ? Units.px(7) : 0
                    verticalAlignment: Text.AlignVCenter
                    text: row.label + (row.changed ? "  •" : "")
                    size: 4.2
                }
                Rectangle {
                    id: button
                    y: head.height
                    width: parent.width
                    height: Units.px(row.kind === "option" ? 10 : 13)
                    radius: Units.px(2.4)
                    color: row.kind === "info" ? "transparent" : row.on && row.kind === "option" ? "#a6e08a" : Qt.lighter(Theme.surface, 1.04)
                    border.color: Theme.dim
                    border.width: row.kind === "info" ? 0 : Units.px(0.4)
                    YText {
                        visible: row.parts.length === 0
                        anchors.fill: parent
                        anchors.leftMargin: Units.px(3)
                        anchors.rightMargin: Units.px(3)
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        text: row.headed ? row.value : row.label + (row.value ? ": " + row.value : "")
                        size: 4.4
                        color: row.on && row.kind === "option" ? "#23401a" : Theme.text
                    }
                    Row { // the choices side by side
                        id: segments
                        anchors.fill: parent
                        anchors.margins: button.border.width
                        Repeater {
                            model: row.parts
                            delegate: Item {
                                id: part
                                required property int index
                                required property string modelData
                                readonly property bool chosen: row.kind === "toggle" ? (index === 1) === row.on : index === row.choice
                                width: segments.width / row.parts.length
                                height: segments.height
                                Rectangle {
                                    anchors.fill: parent
                                    radius: part.index === 0 || part.index === row.parts.length - 1 ? button.radius - button.border.width : 0
                                    color: part.chosen ? "#a6e08a" : "transparent"
                                }
                                Rectangle { visible: part.index > 0; width: Units.px(0.4); height: parent.height; color: Theme.dim }
                                YText {
                                    anchors.centerIn: parent
                                    width: Math.min(implicitWidth, parent.width - Units.px(2))
                                    text: part.modelData
                                    size: 4.6
                                    color: part.chosen ? "#23401a" : Theme.text
                                }
                                TapHandler { onTapped: Settings.choose(row.index, part.index) }
                            }
                        }
                    }
                    Brackets { visible: row.current }
                    TapHandler { enabled: row.parts.length === 0; onTapped: Settings.activate(row.index) }
                }
            }
        }
        Rectangle { // where in the list this is
            visible: list.visibleArea.heightRatio < 1
            anchors.right: parent.right
            anchors.rightMargin: Units.px(2.4)
            y: Units.px(3) + list.visibleArea.yPosition * (parent.height - Units.px(6))
            width: Units.px(2)
            height: list.visibleArea.heightRatio * (parent.height - Units.px(6))
            radius: width / 2
            color: Theme.surface2
        }
    }
    Rectangle { // close, in the corner
        x: -width * 0.3
        y: parent.height - height * 0.7
        width: Units.px(22)
        height: width
        radius: width / 2
        color: "#d94a4f5c"
        YText { anchors.centerIn: parent; anchors.horizontalCenterOffset: Units.px(2); anchors.verticalCenterOffset: -Units.px(2); text: "✕"; size: 7; font.bold: true; color: "#ffffff" }
        TapHandler { onTapped: Nav.action("back") }
    }
}

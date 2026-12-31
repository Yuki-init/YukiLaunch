import QtQuick

// The selected game of the store: cover, facts and how its download is doing. horizontal: the cover beside the text.
Item {
    id: d
    property bool horizontal: false
    property bool showDescription: true
    readonly property var g: Store.game
    readonly property real gap: Units.px(3)
    readonly property bool running: g.status === "downloading" || g.status === "queued"

    ArtImage {
        id: art
        width: d.horizontal ? d.width * 0.4 : d.width
        height: d.horizontal ? d.height : d.height * 0.42
        source: d.g.cover || ""
        placeholder: d.g.name || ""
        radius: Units.px(Theme.radius)
        verticalAlignment: d.horizontal ? Image.AlignVCenter : Image.AlignTop
    }
    Item {
        x: d.horizontal ? art.width + d.gap : 0
        y: d.horizontal ? 0 : art.height + d.gap
        width: d.width - x
        height: d.height - y
        Column {
            id: head
            width: parent.width
            spacing: Units.px(1)
            YText {
                width: parent.width
                text: d.g.name || ""
                size: 4.8
                font.bold: true
                wrapMode: Text.WordWrap
                maximumLineCount: 2
                lineHeight: 0.95
            }
            Repeater {
                model: [[d.g.year, d.g.developer], [d.g.genre, d.g.players ? d.g.players + (d.g.players === "1" ? " player" : " players") : ""],
                        [d.g.regions, d.g.size]]
                delegate: YText {
                    required property var modelData
                    width: head.width
                    text: modelData.filter(s => !!s).join("  ·  ")
                    visible: text !== ""
                    size: 3.2
                    muted: true
                }
            }
            YText {
                width: parent.width
                text: d.g.statusText || ""
                visible: text !== ""
                size: 3.2
                wrapMode: Text.WordWrap
                maximumLineCount: 3
                color: d.g.status === "failed" ? Theme.danger : d.g.status === "unavailable" ? Theme.dim : Theme.accent
            }
            Rectangle {
                visible: d.running
                width: parent.width
                height: Units.px(1.4)
                radius: height / 2
                color: Theme.surface2
                Rectangle { width: parent.width * (d.g.progress || 0); height: parent.height; radius: height / 2; color: Theme.accent }
            }
        }
        YText {
            anchors.top: head.bottom
            anchors.topMargin: Units.px(2)
            anchors.bottom: parent.bottom
            width: parent.width
            visible: d.showDescription && height > Units.px(4)
            text: d.g.desc || d.g.file || ""
            size: 3.1
            muted: true
            wrapMode: Text.WordWrap
            lineHeight: 1.08
        }
    }
}

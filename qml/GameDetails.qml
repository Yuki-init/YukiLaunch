import QtQuick

// The selected game: art and metadata. horizontal: art beside the text (the DS top screen, wide panes);
// otherwise art above the text.
Item {
    id: d
    property bool horizontal: true
    property bool showDescription: true
    property url art: g.hero || g.cover || ""
    readonly property var g: Nav.game
    readonly property real gap: Units.px(3)

    ArtImage {
        id: art
        x: 0
        y: 0
        width: d.horizontal ? d.width * 0.47 : d.width
        height: d.horizontal ? Math.min(d.height, width * 1.1) : d.height * 0.5
        verticalAlignment: Image.AlignTop
        source: d.art
        placeholder: d.g.name || ""
        radius: Units.px(Theme.radius)
    }

    Item {
        id: meta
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
                size: 5
                font.bold: true
                wrapMode: Text.WordWrap
                maximumLineCount: d.horizontal ? 3 : 2
                lineHeight: 0.95
            }
            Row {
                spacing: Units.px(1.2)
                visible: d.g.favorite === true || (d.g.rating !== undefined && d.g.rating >= 0)
                Icon { name: "star"; color: Theme.favorite; size: 3; visible: d.g.favorite === true }
                YText {
                    visible: d.g.rating !== undefined && d.g.rating >= 0
                    text: d.g.rating >= 0 ? "Rated " + Math.round(d.g.rating * 10) / 2 + "/5" : ""
                    size: 3
                    color: Theme.accent
                }
            }
            YText {
                width: parent.width
                text: [d.g.year, d.g.developer].filter(s => !!s).join("  ·  ")
                visible: text !== ""
                size: 3.3
                muted: true
            }
            YText {
                width: parent.width
                text: [d.g.genre, d.g.players ? d.g.players + (d.g.players === "1" ? " player" : " players") : "",
                       d.g.discs > 1 ? d.g.discs + " discs" : ""]
                      .filter(s => !!s).join("  ·  ")
                visible: text !== ""
                size: 3.3
                muted: true
            }
            YText {
                width: parent.width
                text: d.g.playCount > 0 ? "Played " + d.g.playCount + (d.g.playCount === 1 ? " time" : " times")
                                          + (d.g.playTime ? ", " + d.g.playTime : "")
                                          + (d.g.lastPlayed ? ", last " + d.g.lastPlayed : "") : ""
                visible: text !== ""
                size: 3
                muted: true
            }
            YText {
                width: parent.width
                text: d.g.systemName && Nav.system.kind !== "system" ? d.g.systemName : ""
                visible: text !== ""
                size: 3
                color: Theme.accent
            }
        }
        YText {
            anchors.top: head.bottom
            anchors.topMargin: Units.px(2)
            anchors.bottom: parent.bottom
            width: parent.width
            visible: d.showDescription && height > Units.px(4)
            text: d.g.desc || (d.g.file ? d.g.file : "")
            size: 3.1
            muted: true
            wrapMode: Text.WordWrap
            lineHeight: 1.08
        }
    }
}

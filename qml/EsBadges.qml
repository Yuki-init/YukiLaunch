import QtQuick

// badges: favourite and alternative emulator (the metadata YukiLaunch has), with the theme's icons.
EsItem {
    id: b
    readonly property var shown: {
        const out = []
        if (Nav.game.favorite && p.customBadgeIcon_favorite) out.push(p.customBadgeIcon_favorite)
        if (Nav.game.altEmulator && p.customBadgeIcon_altemulator) out.push(p.customBadgeIcon_altemulator)
        return out
    }
    visible: shown.length > 0
    // ES-DE's layout: lines of badges along direction; a badge is a square, the box's cross size / lines
    readonly property bool column: v("direction", "row") === "column"
    readonly property int lines: Math.max(1, v("lines", 1))
    readonly property real badge: (column ? b.width : b.height) / lines
    readonly property var margin: v("itemMargin", [0.01, 0.01])
    Grid {
        flow: b.column ? Grid.TopToBottom : Grid.LeftToRight
        rows: b.column ? Math.max(1, v("itemsPerLine", 4)) : b.lines
        columnSpacing: b.margin[0] * b.vw
        rowSpacing: b.margin[1] * b.vh
        anchors.horizontalCenter: !b.column && b.v("horizontalAlignment", "left") === "center" ? parent.horizontalCenter : undefined
        anchors.right: b.v("horizontalAlignment", "left") === "right" ? parent.right : undefined
        Repeater {
            model: b.shown
            delegate: EsTintImage {
                required property string modelData
                width: b.badge
                height: b.badge
                source: modelData
                tint: b.v("badgeIconColor", "#ffffff")
                fillMode: Image.PreserveAspectFit
                decodeSize: Qt.size(Units.texture(width), Units.texture(height))
            }
        }
    }
}

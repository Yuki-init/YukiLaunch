import QtQuick

// carousel: systems in the system view (each system's own art, from its own theme), games in the gamelist view.
// Only the slots on screen exist, so a gamelist carousel of thousands of games costs the same as one of ten.
EsItem {
    id: c
    readonly property bool games: viewName === "gamelist"
    readonly property bool vertical: v("type", "horizontal").startsWith("vertical")
    readonly property int count: games ? Nav.gameCount : Library.systemCount
    readonly property int cur: games ? Nav.gameIndex : Nav.systemIndex
    readonly property real maxItems: Math.max(1, v("maxItemCount", 3))
    readonly property var itemSize: v("itemSize", [0.25, 0.155])
    readonly property real itemW: itemSize[0] * vw
    readonly property real itemH: itemSize[1] * vh
    readonly property real itemScale: v("itemScale", 1.2)
    readonly property var margins: v("selectedItemMargins", [0, 0])
    readonly property real spacing: (vertical ? boxH : boxW) / maxItems
    readonly property real unfocusedOpacity: v("unfocusedItemOpacity", 0.5)
    readonly property string valign: v("itemVerticalAlignment", "center")
    readonly property real fontPx: Math.max(6, v("fontSize", 0.085) * vs) * v("textRelativeScale", 1)
    readonly property int slots: count === 0 ? 0 : Math.min(count, Math.ceil(maxItems) + 4)

    boxW: size[0] > 0 ? size[0] * vw : vw
    boxH: size[1] > 0 ? size[1] * vh : 0.2325 * vh

    property real shift: 0
    property int lastCur: -1
    onCurChanged: {
        if (lastCur >= 0 && count > 0) {
            let d = cur - lastCur
            if (d > count / 2) d -= count
            if (d < -count / 2) d += count
            anim.stop()
            shift = Math.max(-3, Math.min(3, shift + d))
            anim.start()
        }
        lastCur = cur
    }
    Component.onCompleted: {
        lastCur = cur
        if (games) Nav.gameHorizontal = !vertical
    }
    Component.onDestruction: if (games) Nav.gameHorizontal = false
    NumberAnimation { id: anim; target: c; property: "shift"; to: 0; duration: 160; easing.type: Easing.OutCubic }

    Rectangle {
        anchors.fill: parent
        color: c.v("color", "#00000000")
        gradient: c.p.colorEnd ? g : null
        Gradient {
            id: g
            orientation: c.v("gradientType", "horizontal") === "horizontal" ? Gradient.Horizontal : Gradient.Vertical
            GradientStop { position: 0; color: c.v("color", "#00000000") }
            GradientStop { position: 1; color: c.v("colorEnd", "#00000000") }
        }
    }
    FontLoader { id: fl; source: c.v("fontPath", "") }

    Repeater {
        model: c.slots
        delegate: Item {
            id: slot
            required property int index
            readonly property int half: Math.floor(c.slots / 2)
            readonly property int item: ((c.cur + index - half) % c.count + c.count) % c.count
            readonly property real o: index - half + c.shift  // position relative to the selected item
            readonly property real near: Math.max(0, 1 - Math.abs(o))
            readonly property real along: o * c.spacing
                                         + (o < 0 ? -c.margins[0] : c.margins[1]) * (c.vertical ? c.vh : c.vw) * Math.min(1, Math.abs(o))
            visible: Math.abs(o) <= c.maxItems / 2 + 0.6
            z: near
            width: c.itemW
            height: c.itemH
            scale: 1 + (c.itemScale - 1) * near
            opacity: c.unfocusedOpacity + (1 - c.unfocusedOpacity) * near
            x: c.vertical ? (c.width - width) / 2 : c.width / 2 + along - width / 2
            y: c.vertical ? c.height / 2 + along - height / 2
                          : c.valign === "top" ? 0 : c.valign === "bottom" ? c.height - height : (c.height - height) / 2
            transformOrigin: c.valign === "top" ? Item.Top : c.valign === "bottom" ? Item.Bottom : Item.Center

            // what to show for this slot's system or game
            readonly property var entry: c.games ? (Nav.games.revision, Nav.games.get(slot.item)) : (Nav.systems.revision, Nav.systems.get(slot.item))
            readonly property string image: c.games
                ? EsData.media(entry.media, c.v("imageType", "marquee")) || c.v("defaultImage", "")
                : (EsTheme.elementProps("system", entry.name || "", "carousel", c.elementName, Units.aspect).staticImage || c.v("defaultImage", ""))

            EsTintImage {
                id: art
                anchors.fill: parent
                visible: slot.image !== "" && slot.visible
                source: slot.visible ? slot.image : ""
                fillMode: Image.PreserveAspectFit
                decodeSize: Qt.size(Units.texture(c.itemW * c.itemScale), Units.texture(c.itemH * c.itemScale))
            }
            Rectangle {
                anchors.fill: parent
                visible: slot.image === "" || !art.ready
                color: c.v("textBackgroundColor", "#00000000")
                Text {
                    anchors.fill: parent
                    anchors.margins: parent.width * 0.06
                    text: EsData.letterCase(c.games ? (slot.entry.name || "") : (slot.entry.fullName || ""), c.v("letterCase", "none"))
                    color: c.v("textColor", "#000000")
                    font.family: fl.status === FontLoader.Ready ? fl.font.family : Theme.font
                    font.pixelSize: c.fontPx / Math.max(1, slot.scale)
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    elide: Text.ElideRight
                    maximumLineCount: 3
                    textFormat: Text.PlainText
                }
            }
            TapHandler {
                onTapped: {
                    if (c.games)
                        slot.item === Nav.gameIndex ? Nav.launchGame(slot.item) : Nav.selectGame(slot.item)
                    else
                        slot.item === Nav.systemIndex ? Nav.openSystem(slot.item) : Nav.selectSystem(slot.item)
                }
            }
        }
    }
}

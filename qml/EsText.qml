import QtQuick

// text, gamelistinfo and clock elements (datetime: EsDateTime).
EsItem {
    id: t
    readonly property string kind: parent ? parent.type : ""
    property string raw: {
        if (kind === "gamelistinfo") return Nav.gameCount ? (Nav.gameIndex + 1) + " / " + Nav.gameCount : ""
        if (p.metadata !== undefined) return EsData.meta(p.metadata)
        if (p.systemdata !== undefined) return EsData.sys(p.systemdata)
        return p.text !== undefined ? String(p.text) : ""
    }
    readonly property string defaultValue: String(v("defaultValue", "")) === ":space:" ? "" : String(v("defaultValue", ""))
    readonly property string shown: EsData.letterCase(raw !== "" ? raw : defaultValue, v("letterCase", "none"))
    readonly property real fontPx: Math.max(6, v("fontSize", 0.045) * vs)
    readonly property real lineSpacing: v("lineSpacing", 1.5)
    readonly property bool singleLine: v("containerType", "vertical") === "horizontal"
                                       || (size[1] > 0 && size[1] * vh < fontPx * lineSpacing * 1.9)
    visible: shown !== ""

    boxW: size[0] > 0 ? size[0] * vw : txt.implicitWidth
    boxH: size[1] > 0 ? size[1] * vh : txt.implicitHeight

    Rectangle {
        anchors.fill: parent
        visible: t.p.backgroundColor !== undefined
        color: t.v("backgroundColor", "transparent")
        radius: t.v("backgroundCornerRadius", 0) * t.vw
    }
    FontLoader { id: fl; source: t.v("fontPath", "") }
    Text {
        id: txt
        width: t.size[0] > 0 ? t.width : implicitWidth
        height: t.size[1] > 0 ? t.height : implicitHeight
        text: t.shown
        textFormat: Text.PlainText
        color: t.v("color", "#ffffff")
        font.family: fl.status === FontLoader.Ready ? fl.font.family : Theme.font
        font.pixelSize: t.fontPx
        lineHeightMode: Text.FixedHeight
        lineHeight: Math.max(t.fontPx * (t.singleLine ? 1.25 : t.lineSpacing), 1)
        wrapMode: t.singleLine || t.size[0] <= 0 ? Text.NoWrap : Text.WordWrap
        elide: Text.ElideRight
        maximumLineCount: t.singleLine ? 1 : Math.max(1, Math.floor(height / lineHeight))
        clip: !t.singleLine
        horizontalAlignment: t.v("horizontalAlignment", "left") === "center" ? Text.AlignHCenter
                           : t.v("horizontalAlignment", "left") === "right" ? Text.AlignRight : Text.AlignLeft
        verticalAlignment: t.v("verticalAlignment", t.singleLine ? "center" : "top") === "center" ? Text.AlignVCenter
                         : t.v("verticalAlignment", "top") === "bottom" ? Text.AlignBottom : Text.AlignTop
        renderType: t.fontPx < 28 ? Text.NativeRendering : Text.QtRendering
    }
}

import QtQuick

// Five stars, filled to the game's rating: the theme's star images, or the built-in star.
EsItem {
    id: r
    readonly property real value: Nav.game.rating !== undefined && Nav.game.rating >= 0 ? Nav.game.rating : 0
    visible: !(v("hideIfZero", false) && value <= 0) && Nav.game.name !== undefined
    readonly property real starH: boxH
    boxH: size[1] > 0 ? size[1] * vh : (size[0] * vw) / 5
    boxW: size[0] > 0 ? size[0] * vw : boxH * 5
    readonly property string filled: v("filledPath", "") || Config.icon("star", "#ffffff")
    readonly property string unfilled: v("unfilledPath", "")

    Row {
        anchors.fill: parent
        Repeater {
            model: 5
            delegate: Item {
                required property int index
                width: r.width / 5
                height: r.height
                EsTintImage {
                    anchors.fill: parent
                    source: r.unfilled || r.filled
                    tint: r.v("color", "#ffffff")
                    opacity: r.unfilled ? 1 : 0.25
                    fillMode: Image.PreserveAspectFit
                    decodeSize: Qt.size(Units.texture(width), Units.texture(height))
                }
                Item {
                    clip: true
                    height: parent.height
                    width: parent.width * Math.max(0, Math.min(1, r.value * 5 - parent.index))
                    EsTintImage {
                        width: r.width / 5
                        height: r.height
                        source: r.filled
                        tint: r.v("color", "#ffffff")
                        fillMode: Image.PreserveAspectFit
                        decodeSize: Qt.size(Units.texture(width), Units.texture(height))
                    }
                }
            }
        }
    }
}

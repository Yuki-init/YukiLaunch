import QtQuick

// image and video elements. A video element shows its static image: YukiLaunch does not play videos.
EsItem {
    id: im
    readonly property bool isVideo: parent && parent.type === "video"
    readonly property string imageType: v("imageType", isVideo ? "screenshot, miximage, titlescreen" : "")
    readonly property string gameSrc: imageType !== "" ? EsData.media(Nav.game.media, imageType) : ""
    readonly property string src: imageType !== "" ? (gameSrc || v("default", "")) : v("path", v("default", ""))
    readonly property bool solid: p.solid !== undefined && imageType === ""
    readonly property var maxSize: v("maxSize", null)
    readonly property real ratio: solid ? 1 : pic.implicitRatio
    visible: solid || src !== ""

    boxW: {
        if (size[0] > 0) return size[0] * vw
        if (size[1] > 0) return size[1] * vh * ratio
        if (maxSize) {
            const mw = maxSize[0] * vw, mh = maxSize[1] * vh
            return ratio > 0 ? Math.min(mw, mh * ratio) : mw
        }
        return pic.implicitW
    }
    boxH: {
        if (size[1] > 0) return size[1] * vh
        if (size[0] > 0) return ratio > 0 ? size[0] * vw / ratio : 0
        if (maxSize) {
            const mw = maxSize[0] * vw, mh = maxSize[1] * vh
            return ratio > 0 ? Math.min(mh, mw / ratio) : mh
        }
        return pic.implicitH
    }

    Rectangle {
        anchors.fill: parent
        visible: im.solid
        color: im.p.solid || "transparent"
        gradient: im.p.colorEnd && im.p.colorEnd !== im.p.color ? grad : null
        Gradient {
            id: grad
            orientation: im.p.gradientType === "horizontal" ? Gradient.Horizontal : Gradient.Vertical
            GradientStop { position: 0; color: im.p.color || "white" }
            GradientStop { position: 1; color: im.p.colorEnd || "white" }
        }
    }
    EsTintImage {
        id: pic
        anchors.fill: parent
        visible: !im.solid
        source: im.solid ? "" : im.src
        tint: im.v("color", "#ffffff")
        mirror: im.v("flipHorizontal", false)
        smooth: im.v("interpolation", "linear") !== "nearest"
        fillMode: im.v("tile", false) ? Image.Tile : Image.Stretch
        // decoded at the size it is drawn: the box when it is known, else the box it must fit in
        decodeSize: im.v("tile", false) ? Qt.size(0, 0)
                  : im.size[0] > 0 && im.size[1] > 0 ? Qt.size(Units.texture(im.boxW), Units.texture(im.boxH))
                  : im.maxSize ? Qt.size(Units.texture(im.maxSize[0] * im.vw), Units.texture(im.maxSize[1] * im.vh))
                  : im.size[0] > 0 ? Qt.size(Units.texture(im.size[0] * im.vw), 0)
                  : im.size[1] > 0 ? Qt.size(0, Units.texture(im.size[1] * im.vh))
                  : Qt.size(0, 0)
    }
}

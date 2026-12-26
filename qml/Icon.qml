import QtQuick

// A vector icon from assets/icons (or the theme's icons/), tinted, rasterised at its exact device size.
Image {
    property string name
    property real size: 4
    property color color: Theme.text
    source: name ? Config.icon(name, color.toString()) : ""
    width: Units.px(size)
    height: width
    sourceSize.width: Math.ceil(width * Units.dpr)
    sourceSize.height: Math.ceil(height * Units.dpr)
    fillMode: Image.PreserveAspectFit
    smooth: true
}

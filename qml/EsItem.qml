import QtQuick

// Base of every ES-DE theme element: ES-DE's geometry. pos and size are fractions of the screen, origin a
// fraction of the element; fonts are fractions of the screen's height (its short side here).
Item {
    id: el
    readonly property var p: parent && parent.props ? parent.props : ({})
    readonly property real vw: parent && parent.vw ? parent.vw : 0
    readonly property real vh: parent && parent.vh ? parent.vh : 0
    readonly property real vs: Math.min(vw, vh)
    readonly property string elementName: parent && parent.name ? parent.name : ""
    readonly property string viewName: parent && parent.viewName ? parent.viewName : ""
    function v(name, def) { return p[name] !== undefined ? p[name] : def }
    readonly property var pos: v("pos", [0, 0])
    property var origin: v("origin", [0, 0])
    readonly property var size: v("size", [0, 0])
    property real boxW: size[0] * vw
    property real boxH: size[1] * vh
    width: boxW
    height: boxH
    x: pos[0] * vw - origin[0] * width
    y: pos[1] * vh - origin[1] * height
    rotation: v("rotation", 0)
    opacity: v("opacity", 1)
}

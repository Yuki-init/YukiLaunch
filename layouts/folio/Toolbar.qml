import QtQuick
import Yuki

// The shortcuts along the top: settings in a corner of its own, the lists and media, and the size of the tiles.
// Touch, or up from the top row of tiles.
Item {
    id: bar
    readonly property var looks: ({
        "quick": ["sliders", "#ffffff", "Quick settings"], "search": ["search", "#e08a1e", "Find a game"], "store": ["store", "#d8434e", "Game store"],
        "list:favorites": ["star", "#e2ad00", "Favorites"], "list:recent": ["clock", "#23a884", "Recently played"],
        "media:music": ["music", "#d2559b", "Music"], "media:video": ["video", "#cf4b4b", "Videos"], "media:photo": ["photo", "#3f86d8", "Photos"],
        "list:tools": ["tools", "#5a9e32", "Tools"], "bigger": ["tile-one", "#ffffff", "Bigger tiles"], "smaller": ["tile-four", "#ffffff", "Smaller tiles"] })
    readonly property var ids: ["quick", "search"].concat(Config.store ? ["store"] : [], ["list:favorites", "list:recent"], Media.kinds.map(k => "media:" + k.id), ["list:tools", "bigger", "smaller"])
    readonly property string label: Nav.toolbarIndex < 0 ? "" : (looks[ids[Nav.toolbarIndex]] || ["", "", ""])[2]
    Binding { target: Nav; property: "toolbar"; value: bar.ids }
    height: Units.px(13)

    component Key: Item {
        id: key
        property string what
        property bool corner: false
        readonly property bool current: Nav.toolbarIndex >= 0 && bar.ids[Nav.toolbarIndex] === what
        width: corner ? Units.px(12) : Math.min(Units.px(12), Math.floor((bar.width - Units.px(42)) / (bar.ids.length - 3)))
        height: bar.height
        opacity: what === "bigger" && Config.tileRows === 1 || what === "smaller" && Config.tileRows === 3 ? 0.4 : 1
        Rectangle { // an outline of white keeps the icon readable on any wallpaper
            visible: !key.corner
            anchors.centerIn: parent
            width: Units.px(9.6)
            height: width
            radius: Units.px(2.4)
            color: tap.pressed ? "#ffffff" : "#e6ffffff"
            border.color: bar.looks[key.what][1]
            border.width: Units.px(0.6)
        }
        Icon {
            anchors.centerIn: parent
            name: bar.looks[key.what][0]
            color: bar.looks[key.what][1]
            size: key.corner ? 6.6 : 6
        }
        Item {
            anchors.centerIn: parent
            width: Units.px(9.6)
            height: width
            Brackets { visible: key.current; arm: Units.px(2.6); thick: Units.px(1) }
        }
        TapHandler { id: tap; onTapped: Nav.run(key.what) }
    }
    component Corner: Rectangle {
        color: Qt.alpha(Qt.darker(Theme.accent, 1.5), 0.62)
        height: bar.height
        radius: Units.px(2)
        Rectangle { width: parent.width; height: parent.radius; color: parent.color; visible: false }
    }
    Corner { x: -radius; y: -radius; width: Units.px(16) + radius; height: bar.height + radius }
    Key { what: "quick"; corner: true; x: Units.px(2) }
    Corner { x: bar.width - Units.px(24); y: -radius; width: Units.px(24) + radius; height: bar.height + radius }
    Key { what: "bigger"; corner: true; x: bar.width - Units.px(23.5) }
    Key { what: "smaller"; corner: true; x: bar.width - Units.px(12.5) }
    Row {
        anchors.centerIn: parent
        anchors.horizontalCenterOffset: -Units.px(4)
        Repeater {
            model: bar.ids.slice(1, -2)
            delegate: Key { required property string modelData; what: modelData }
        }
    }
}

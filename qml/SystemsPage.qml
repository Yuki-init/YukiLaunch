import QtQuick

// Single screen, systems: one row of square tiles with the selected one's name over it, and round shortcuts under them,
// reached with down. A line and the button hints along the bottom.
Item {
    id: page
    readonly property real margin: Units.px(Units.aspect >= 1.5 ? 10 : 7)
    readonly property real tile: Units.px(36)
    readonly property real above: Math.round((height - Units.px(100)) * 0.4) // more room above on a tall screen
    readonly property bool onRow: Nav.toolbarIndex < 0
    readonly property var looks: ({ "search": ["search", "Find a game", "#2fb344"], "surprise": ["shuffle", "Surprise me", "#f0a020"],
        "media:music": ["music", "Music", "#e0559b"], "media:video": ["video", "Videos", "#f08a24"], "media:photo": ["photo", "Photos", "#3b82f0"],
        "store": ["store", "Game store", "#ff5a4e"],
        "settings": ["sliders", "Settings", ""], "power": ["power", "Power", ""] })
    readonly property var ids: ["search", "surprise"].concat(Config.store ? ["store"] : [], Media.kinds.map(k => "media:" + k.id), ["settings", "power"])
    Binding { target: Nav; property: "toolbar"; value: page.ids }
    Component.onCompleted: Nav.toolbarBelow = true

    Rectangle { // where the user's picture would be: the menu
        x: Units.px(5)
        y: Units.px(4)
        width: Units.px(9)
        height: width
        radius: width / 2
        color: Theme.surface
        border.color: Theme.surface2
        border.width: Units.px(0.4)
        Icon { anchors.centerIn: parent; name: "yuki"; color: Theme.accent; size: 5.6 }
        TapHandler { onTapped: Nav.action("menu") }
    }
    Row {
        anchors.right: parent.right
        anchors.rightMargin: Units.px(5)
        y: Units.px(4)
        height: Units.px(9)
        spacing: Units.px(2.4)
        Icon { visible: Player.music; anchors.verticalCenter: parent.verticalCenter; name: Player.paused ? "pause" : "music"; size: 3.8 }
        YText { anchors.verticalCenter: parent.verticalCenter; text: Device.time; size: 4.2 }
        Battery { visible: Device.battery >= 0; anchors.verticalCenter: parent.verticalCenter }
    }

    YText { // the selected system's name, over its tile
        readonly property Item target: row.currentItem
        x: Math.max(Units.px(5), Math.min(page.width - width - Units.px(5), (target ? target.x - row.contentX : page.margin)))
        y: page.above + Units.px(18.2)
        width: Math.min(implicitWidth, page.width - Units.px(10))
        text: Nav.system.fullName || ""
        size: 4.4
        color: Theme.accent
        opacity: page.onRow ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 100 } }
    }
    ListView {
        id: row
        y: page.above + Units.px(24)
        width: parent.width
        height: page.tile + Units.px(4)
        orientation: ListView.Horizontal
        model: Nav.systems
        currentIndex: Nav.systemIndex
        spacing: Units.px(1.6)
        leftMargin: page.margin
        rightMargin: page.margin
        highlightRangeMode: ListView.ApplyRange // the row moves only when the selection reaches an edge
        preferredHighlightBegin: page.margin
        preferredHighlightEnd: width - page.margin
        highlightMoveDuration: 160
        highlightMoveVelocity: -1
        boundsBehavior: Flickable.DragOverBounds
        Component.onCompleted: positionViewAtIndex(currentIndex, ListView.Contain)
        delegate: Item {
            id: card
            required property int index
            required property string name
            required property string fullName
            required property string logo
            required property string icon
            required property string kind
            required property int count
            readonly property bool current: index === Nav.systemIndex
            width: page.tile
            height: row.height
            z: current ? 1 : 0
            Rectangle { // the cursor: a frame a little away from the tile, that breathes for a while and then rests
                id: cursor
                property real out: Units.px(1.3)
                visible: card.current && page.onRow
                anchors.fill: face
                anchors.margins: -out
                color: Theme.bg
                border.color: Theme.accent
                border.width: Units.px(0.8)
                radius: Units.px(Theme.radius)
                SequentialAnimation on border.color {
                    running: cursor.visible && Qt.application.state === Qt.ApplicationActive
                    loops: 10
                    ColorAnimation { to: Qt.lighter(Theme.accent, 1.45); duration: 600; easing.type: Easing.InOutSine }
                    ColorAnimation { to: Theme.accent; duration: 600; easing.type: Easing.InOutSine }
                }
            }
            Rectangle {
                id: face
                y: Units.px(2)
                width: page.tile
                height: width
                scale: press.pressed ? 0.96 : 1
                readonly property color base: logoArt.ready ? Theme.surface : Theme.tile(card.index)
                gradient: Gradient {
                    GradientStop { position: 0; color: Qt.lighter(face.base, 1.14) }
                    GradientStop { position: 1; color: face.base }
                }
                ArtImage { id: logoArt; anchors.fill: parent; anchors.margins: Units.px(3); source: card.logo }
                Icon {
                    visible: !logoArt.ready
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: parent.height * 0.13
                    name: card.icon
                    color: "#ffffff"
                    size: 17
                }
                YText {
                    visible: !logoArt.ready
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: parent.height * 0.66
                    width: parent.width - Units.px(3)
                    height: parent.height * 0.24
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    text: card.kind === "system" ? card.name.toUpperCase() : card.fullName
                    color: "#ffffff"
                    size: 6
                    font.bold: true
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: Math.round(Units.u * 3)
                }
                TapHandler { id: press; onTapped: card.current && page.onRow ? Nav.openSystem(card.index) : Nav.selectSystem(card.index) }
            }
        }
    }

    Row { // the shortcuts; the selected one says what it is
        id: dock
        anchors.horizontalCenter: parent.horizontalCenter
        y: page.above + Units.px(68)
        spacing: Units.px(page.ids.length > 7 ? 1.6 : 2.4)
        Repeater {
            model: page.ids
            delegate: Item {
                id: key
                required property string modelData
                required property int index
                readonly property var look: page.looks[modelData] || ["menu", "", ""]
                readonly property bool current: Nav.toolbarIndex === index
                width: Math.min(Units.px(11), Math.floor((page.width - Units.px(10)) / page.ids.length - dock.spacing))
                height: width
                Rectangle {
                    anchors.centerIn: parent
                    width: parent.width + Units.px(2)
                    height: width
                    radius: width / 2
                    visible: key.current
                    color: "transparent"
                    border.color: Theme.accent
                    border.width: Units.px(0.7)
                }
                Rectangle {
                    anchors.fill: parent
                    radius: width / 2
                    color: touch.pressed ? Theme.selection : Theme.surface
                    Icon { anchors.centerIn: parent; name: key.look[0]; size: 5.6; color: key.look[2] || Theme.dim }
                    TapHandler { id: touch; onTapped: Nav.run(key.modelData) }
                }
                YText {
                    visible: key.current
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: parent.bottom
                    anchors.topMargin: Units.px(1.6)
                    text: key.look[1]
                    size: 3.4
                    color: Theme.accent
                }
            }
        }
    }

    Rectangle {
        x: Units.px(3)
        width: parent.width - 2 * x
        height: Math.max(1, Units.px(0.25))
        anchors.bottom: hints.top
        anchors.bottomMargin: Units.px(0.6)
        color: Theme.dim
        opacity: 0.7
    }
    Row {
        x: Units.px(5)
        height: hints.height
        anchors.verticalCenter: hints.verticalCenter
        spacing: Units.px(1.8)
        Icon { anchors.verticalCenter: parent.verticalCenter; name: Nav.system.kind === "favorites" ? "star" : Nav.system.icon || "gamepad"; size: 4.6 }
        YText { anchors.verticalCenter: parent.verticalCenter; text: (Nav.system.count || 0) + (Nav.system.count === 1 ? " game" : " games"); size: 3.2; muted: true }
    }
    HintBar {
        id: hints
        anchors.right: parent.right
        anchors.rightMargin: Units.px(5)
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Units.px(0.8)
        solid: true
        hints: [{ key: "menu", text: "Options" }, { key: "accept", text: page.onRow ? "Open" : "OK" }]
    }
}

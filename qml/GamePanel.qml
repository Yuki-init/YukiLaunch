import QtQuick

// The bottom screen while a one-screen game runs on the top one: the game's own little menu, to touch. After a while
// untouched it goes dark, all but a line. GamePanel (panel.*) says what is on it.
Rectangle {
    id: root
    color: Theme.bg
    MouseArea { anchors.fill: parent; onPressed: Panel.wake() } // and nothing reaches the list underneath

    component Tile: Rectangle {
        id: tile
        property string action
        property string icon
        property string label
        property string note
        property color tint: Theme.accent
        radius: Units.px(3)
        color: area.pressed ? Theme.selection : Theme.surface
        border.color: Theme.surface2
        border.width: Units.px(0.3)
        opacity: enabled ? 1 : 0.45
        Row {
            x: Units.px(4)
            width: parent.width - 2 * x
            anchors.verticalCenter: parent.verticalCenter
            spacing: Units.px(3)
            Icon { id: glyph; anchors.verticalCenter: parent.verticalCenter; name: tile.icon; color: tile.tint; size: 6 }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - glyph.width - parent.spacing
                YText { width: parent.width; text: tile.label; size: 3.7; font.bold: true }
                YText { width: parent.width; visible: text !== ""; text: tile.note; size: 2.9; muted: true }
            }
        }
        MouseArea { id: area; anchors.fill: parent; onClicked: Panel.press(tile.action) }
    }

    Item {
        id: page
        anchors.fill: parent
        anchors.margins: Units.px(4)
        visible: Panel.awake
        enabled: Panel.question === ""

        Item {
            id: head
            width: parent.width
            height: Units.px(20)
            ArtImage {
                id: cover
                visible: source.toString() !== ""
                width: visible ? Units.px(18) : 0
                height: parent.height
                source: Panel.game.cover || ""
            }
            Column {
                anchors.left: cover.right
                anchors.leftMargin: cover.visible ? Units.px(3.5) : 0
                anchors.right: status.left
                anchors.rightMargin: Units.px(3)
                anchors.verticalCenter: parent.verticalCenter
                spacing: Units.px(1)
                YText {
                    width: parent.width
                    text: Panel.game.name || ""
                    size: 5
                    font.bold: true
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                }
                YText {
                    width: parent.width
                    text: Panel.message !== "" ? Panel.message : Panel.paused ? "Paused" : Panel.game.system || ""
                    size: 3.3
                    color: Panel.message !== "" || Panel.paused ? Theme.accent : Theme.dim
                }
            }
            StatusBar { id: status; anchors.right: parent.right; anchors.top: parent.top }
        }

        Grid {
            id: grid
            visible: Panel.controls
            anchors.top: head.bottom
            anchors.topMargin: Units.px(3)
            anchors.bottom: parent.bottom
            width: parent.width
            columns: 2
            spacing: Units.px(2.5)
            readonly property real w: (width - spacing) / 2
            readonly property int rows: Panel.discs > 1 ? 5 : 4
            readonly property real h: (height - (rows - 1) * spacing) / rows
            Tile { width: grid.w; height: grid.h; action: "save"; icon: "save"; label: "Create restore point" }
            Tile {
                width: grid.w; height: grid.h; action: "load"; icon: "restore"; label: "Load restore point"
                enabled: Panel.restorePoint !== ""
                note: Panel.restorePoint || "None yet"
            }
            Tile { width: grid.w; height: grid.h; action: "pause"; icon: Panel.paused ? "play" : "pause"; label: Panel.paused ? "Resume" : "Pause" }
            Tile { width: grid.w; height: grid.h; action: "forward"; icon: "forward"; label: "Fast forward"; note: "On or off" }
            Tile { width: grid.w; height: grid.h; action: "screenshot"; icon: "camera"; label: "Screenshot" }
            Tile { width: grid.w; height: grid.h; action: "menu"; icon: "sliders"; label: "RetroArch menu"; note: "On the top screen" }
            Tile { visible: Panel.discs > 1; width: grid.w; height: grid.h; action: "prevDisc"; icon: "disc-prev"; label: "Previous disc" }
            Tile { visible: Panel.discs > 1; width: grid.w; height: grid.h; action: "nextDisc"; icon: "disc-next"; label: "Next disc"; note: Panel.discs + " discs" }
            Tile { width: grid.w; height: grid.h; action: "reset"; icon: "reset"; label: "Reset" }
            Tile { width: grid.w; height: grid.h; action: "quit"; icon: "power"; label: "Quit game"; tint: Theme.favorite }
        }
        Tile { // an emulator that takes no commands
            visible: !Panel.controls
            anchors.horizontalCenter: parent.horizontalCenter
            y: (parent.height + head.height - height) / 2
            width: Units.px(60)
            height: Units.px(18)
            action: "quit"; icon: "power"; label: "Quit game"; tint: Theme.favorite
        }
    }

    Rectangle { // the question
        anchors.fill: parent
        visible: Panel.awake && Panel.question !== ""
        color: Theme.shade
        MouseArea { anchors.fill: parent; onClicked: Panel.press("no") }
        Rectangle {
            anchors.centerIn: parent
            width: Math.min(parent.width - Units.px(12), Units.px(110))
            height: ask.height + Units.px(12)
            radius: Units.px(4)
            color: Theme.surface
            border.color: Theme.surface2
            border.width: Units.px(0.3)
            MouseArea { anchors.fill: parent }
            Column {
                id: ask
                anchors.centerIn: parent
                width: parent.width - Units.px(12)
                spacing: Units.px(6)
                YText {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: Panel.question
                    size: 4.2
                }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter
                    spacing: Units.px(4)
                    Repeater {
                        model: [{ id: "no", text: "Cancel" }, { id: "yes", text: Panel.answer }]
                        delegate: Rectangle {
                            id: button
                            required property var modelData
                            width: Units.px(38)
                            height: Units.px(14)
                            radius: Units.px(3)
                            color: tap.pressed ? Theme.selection : Theme.surface2
                            border.color: modelData.id === "yes" ? Theme.accent : "transparent"
                            border.width: Units.px(0.5)
                            YText { anchors.centerIn: parent; text: button.modelData.text; size: 4; font.bold: true }
                            MouseArea { id: tap; anchors.fill: parent; onClicked: Panel.press(button.modelData.id) }
                        }
                    }
                }
            }
        }
    }

    Column { // left alone
        anchors.centerIn: parent
        visible: !Panel.awake
        opacity: 0.35
        spacing: Units.px(2.5)
        Icon { anchors.horizontalCenter: parent.horizontalCenter; name: "yuki"; color: Theme.dim; size: 9 }
        YText { anchors.horizontalCenter: parent.horizontalCenter; text: "Touch for the game menu"; size: 3.4; muted: true }
    }
    Rectangle { anchors.fill: parent; z: -1; visible: !Panel.awake; color: "black" }
}

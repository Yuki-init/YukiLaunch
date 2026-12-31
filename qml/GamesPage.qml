import QtQuick

// Single screen, games. Wide and 4:3 screens: list on the left, details on the right.
// Square and tall screens (720x720): details on top, list below.
Item {
    id: page
    readonly property bool sideBySide: Units.aspect >= 1.2
    readonly property real margin: Units.px(4)

    Item {
        id: header
        x: page.margin
        width: parent.width - 2 * page.margin
        height: Units.px(13)
        Icon {
            id: back
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: Units.px(0.5)
            name: Nav.system.icon || "gamepad"
            size: 5.4
            TapHandler { onTapped: Nav.action("back") }
        }
        YText {
            id: title
            anchors.left: back.right
            anchors.leftMargin: Units.px(2.4)
            anchors.verticalCenter: back.verticalCenter
            // shrinks (and elides) before it reaches the count and the status bar
            width: Math.min(implicitWidth, header.width - back.width - count.width - status.width - Units.px(8))
            text: Nav.system.fullName || ""
            size: 4.6
        }
        YText {
            id: count
            anchors.left: title.right
            anchors.leftMargin: Units.px(1.2)
            anchors.verticalCenter: back.verticalCenter
            text: Nav.gameCount ? (Nav.gameIndex + 1) + " / " + Nav.gameCount : ""
            size: 3.1
            muted: true
        }
        StatusBar {
            id: status
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.verticalCenterOffset: Units.px(0.5)
        }
    }

    component Line: Rectangle { x: Units.px(3); width: page.width - 2 * x; height: Math.max(1, Units.px(0.25)); color: Theme.dim; opacity: 0.7 }
    Line { y: header.height }
    Line { id: floor; anchors.bottom: hints.top; anchors.bottomMargin: Units.px(0.6) }
    Rectangle { // between the list and the details
        visible: page.sideBySide
        x: body.x + list.width + Units.px(2)
        y: body.y
        width: Math.max(1, Units.px(0.2))
        height: body.height
        color: Theme.dim
        opacity: 0.35
    }

    Item {
        id: body
        anchors.top: header.bottom
        anchors.topMargin: Units.px(2)
        anchors.bottom: floor.top
        anchors.bottomMargin: Units.px(2)
        x: page.margin
        width: parent.width - 2 * page.margin

        GameList {
            id: list
            width: page.sideBySide ? body.width * 0.45 : body.width
            height: page.sideBySide ? body.height : body.height * 0.48
            y: page.sideBySide ? 0 : body.height - height
            focus: true
        }
        GameDetails {
            x: page.sideBySide ? list.width + Units.px(4) : 0
            width: body.width - x
            height: page.sideBySide ? body.height : body.height - list.height - Units.px(3)
            horizontal: !page.sideBySide
            showDescription: page.sideBySide || height > Units.px(40)
        }
    }

    HintBar {
        id: hints
        anchors.right: parent.right
        anchors.rightMargin: page.margin
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Units.px(0.8)
        solid: true
        hints: [
            { key: "menu", text: "Options" },
            { key: "favorite", text: Nav.game.favorite ? "Unfavorite" : "Favorite" },
            { key: "back", text: "Back" },
            { key: "accept", text: "Start" }
        ]
    }
}

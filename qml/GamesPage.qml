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
            name: "back"
            color: Theme.dim
            size: 4.4
            TapHandler { onTapped: Nav.action("back") }
        }
        YText {
            id: title
            anchors.left: back.right
            anchors.leftMargin: Units.px(1.2)
            anchors.verticalCenter: back.verticalCenter
            // shrinks (and elides) before it reaches the count and the status bar
            width: Math.min(implicitWidth, header.width - back.width - count.width - status.width - Units.px(6))
            text: Nav.system.fullName || ""
            size: 4.6
            font.bold: true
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

    Item {
        id: body
        anchors.top: header.bottom
        anchors.bottom: hints.top
        anchors.bottomMargin: Units.px(1)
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
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: Units.px(3)
        hints: [
            { key: "accept", text: "Launch" },
            { key: "back", text: "Back" },
            { key: "favorite", text: Nav.game.favorite ? "Unfavorite" : "Favorite" },
            { key: "menu", text: "Menu" }
        ]
    }
}

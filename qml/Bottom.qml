import QtQuick

// Dual screen, bottom (DS/3DS style): the touch screen. Systems and games as a carousel (DsCarousel) under a
// header, hints that are buttons. The top screen shows the selection large. Always YukiLaunch's own look: ES-DE
// themes are laid out for one screen, so on two screens they are not used.
Window {
    id: win
    color: Theme.bg
    // the carousel is one row: left/right step through it, up/down jump by letter in games
    Component.onCompleted: { Nav.systemColumns = 1; Nav.gameColumns = 1; Nav.gameHorizontal = true }

    Background { anchors.fill: parent }

    Rectangle {
        id: header
        width: parent.width
        height: Units.px(12)
        color: Theme.surface
        Rectangle { // back: a big touch target
            id: back
            visible: Nav.view === "games"
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: Units.px(1.5)
            width: visible ? Units.px(10) : 0
            height: Units.px(10)
            radius: Units.px(Theme.radius)
            color: backTap.pressed ? Theme.selection : "transparent"
            Icon { anchors.centerIn: parent; name: "back"; size: 5 }
            TapHandler { id: backTap; onTapped: Nav.action("back") }
        }
        Icon {
            id: logo
            visible: Nav.view !== "games"
            anchors.left: parent.left
            anchors.leftMargin: Units.px(3.5)
            anchors.verticalCenter: parent.verticalCenter
            name: "yuki"
            color: Theme.accent
            size: 4.4
        }
        YText {
            anchors.left: back.visible ? back.right : logo.right
            anchors.leftMargin: Units.px(back.visible ? 1 : 2)
            anchors.right: count.left
            anchors.rightMargin: Units.px(2)
            anchors.verticalCenter: parent.verticalCenter
            text: Nav.view === "games" ? (Nav.system.fullName || "") : "Systems"
            size: 4.2
            font.bold: true
            elide: Text.ElideRight
        }
        YText {
            id: count
            anchors.right: parent.right
            anchors.rightMargin: Units.px(3)
            anchors.verticalCenter: parent.verticalCenter
            text: Nav.view === "games"
                  ? (Nav.gameCount ? (Nav.gameIndex + 1) + " / " + Nav.gameCount : "")
                  : (Nav.systemIndex + 1) + " / " + Library.systemCount
            size: 3.1
            muted: true
        }
    }

    DsCarousel {
        id: systems
        anchors.top: header.bottom
        anchors.bottom: sysHints.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: Units.px(4)
        opacity: Nav.view === "systems" ? 1 : 0
        visible: opacity > 0
        enabled: Nav.view === "systems"
        Behavior on opacity { NumberAnimation { duration: 140 } }
    }
    HintBar {
        id: sysHints
        visible: Nav.view === "systems"
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: Units.px(2.5)
        hints: [{ key: "accept", text: "Open" }, { key: "menu", text: "Menu" }]
    }

    Loader { // created on first use, like the games page on one screen
        anchors.top: header.bottom
        anchors.bottom: gameHints.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: Units.px(4)
        active: Nav.view === "games" || item !== null
        opacity: Nav.view === "games" ? 1 : 0
        visible: opacity > 0
        enabled: Nav.view === "games"
        Behavior on opacity { NumberAnimation { duration: 140 } }
        sourceComponent: DsCarousel { games: true }
    }
    HintBar {
        id: gameHints
        visible: Nav.view === "games"
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: Units.px(2.5)
        hints: [
            { key: "accept", text: "Launch" },
            { key: "back", text: "Back" },
            { key: "favorite", text: Nav.game.favorite ? "Unfavorite" : "Favorite" },
            { key: "menu", text: "Menu" }
        ]
    }

    StateOverlay {}
    Toast {}
    MenuOverlay {}
    LaunchOverlay {}
}

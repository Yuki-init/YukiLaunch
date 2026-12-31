import QtQuick

// Two screens, bottom: the touch screen. The home screen of one screen (SystemsPage), and a system's games as a row of box
// art (DsCarousel). The top screen shows the selection large.
Window {
    id: win
    color: Theme.bg
    // one row: left and right step through it, up and down jump by letter in games
    Component.onCompleted: { Nav.systemColumns = 1; Nav.gameColumns = 1; Nav.gameHorizontal = true }

    Background { anchors.fill: parent }

    SystemsPage {
        anchors.fill: parent
        status: false
        opacity: Nav.view === "systems" ? 1 : 0
        visible: opacity > 0
        enabled: Nav.view === "systems"
        Behavior on opacity { NumberAnimation { duration: 140 } }
    }
    Loader { // created on first use, like the games page on one screen
        anchors.fill: parent
        active: Nav.view === "games" || item !== null
        opacity: Nav.view === "games" ? 1 : 0
        visible: opacity > 0
        enabled: Nav.view === "games"
        Behavior on opacity { NumberAnimation { duration: 140 } }
        sourceComponent: Item {
            id: games
            component Line: Rectangle { x: Units.px(3); width: games.width - 2 * x; height: Math.max(1, Units.px(0.25)); color: Theme.dim; opacity: 0.7 }
            Item {
                id: header
                width: parent.width
                height: Units.px(13)
                Rectangle { // back: a big touch target
                    id: back
                    x: Units.px(3)
                    anchors.verticalCenter: parent.verticalCenter
                    width: Units.px(10)
                    height: width
                    radius: width / 2
                    color: backTap.pressed ? Theme.selection : "transparent"
                    Icon { anchors.centerIn: parent; name: "back"; size: 5 }
                    TapHandler { id: backTap; onTapped: Nav.action("back") }
                }
                YText {
                    anchors.left: back.right
                    anchors.leftMargin: Units.px(1)
                    anchors.right: count.left
                    anchors.rightMargin: Units.px(2)
                    anchors.verticalCenter: parent.verticalCenter
                    text: Nav.system.fullName || ""
                    size: 4.6
                }
                YText {
                    id: count
                    anchors.right: parent.right
                    anchors.rightMargin: Units.px(5)
                    anchors.verticalCenter: parent.verticalCenter
                    text: Nav.gameCount ? (Nav.gameIndex + 1) + " / " + Nav.gameCount : ""
                    size: 3.1
                    muted: true
                }
            }
            Line { y: header.height }
            DsCarousel {
                anchors.top: header.bottom
                anchors.bottom: floor.top
                anchors.topMargin: Units.px(2)
                width: parent.width
            }
            Line { id: floor; anchors.bottom: hints.top; anchors.bottomMargin: Units.px(0.6) }
            HintBar {
                id: hints
                anchors.right: parent.right
                anchors.rightMargin: Units.px(5)
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Units.px(0.8)
                solid: true
                hints: [{ key: "menu", text: "Options" }, { key: "favorite", text: Nav.game.favorite ? "Unfavorite" : "Favorite" },
                        { key: "back", text: "Back" }, { key: "accept", text: "Start" }]
            }
        }
    }

    StateOverlay {}
    MenuOverlay {}
    Toast {}
    LaunchOverlay {}
}

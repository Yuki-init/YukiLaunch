import QtQuick

// One screen: handhelds (640x480, 720x720, 1920x1080) and monitors. The layout reflows by aspect ratio; sizes
// are in units of the short side, so the same layout serves every resolution.
Window {
    id: win
    color: Theme.bg
    // gameHorizontal: back from the DS layout (docked)
    Component.onCompleted: { Nav.systemColumns = 1; Nav.gameColumns = 1; Nav.gameHorizontal = false }

    Background {
        anchors.fill: parent
        inGames: Nav.view === "games"
        backdrop: Nav.view === "games" ? (Nav.game.shot || "") : ""
    }
    SystemsPage {
        anchors.fill: parent
        opacity: Nav.view === "systems" ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
    }
    Loader {
        // created on first use: nothing of the games page is held in memory before a system is opened
        anchors.fill: parent
        active: Nav.view === "games" || item !== null
        sourceComponent: GamesPage {}
        opacity: Nav.view === "games" ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
    }
    StateOverlay {}
    MenuOverlay {}
    Toast {}
    LaunchOverlay {}
}

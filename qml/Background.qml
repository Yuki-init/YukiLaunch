import QtQuick

// The window's background: the theme's gradient, its background.png/jpg if it has one, and optionally a faint
// copy of the selected game's screenshot.
Rectangle {
    id: bg
    property url backdrop: ""
    property bool inGames: false // a game's own picture shows even if it has no screenshot
    gradient: Gradient {
        GradientStop { position: 0; color: Theme.bg2 }
        GradientStop { position: 1; color: Theme.bg }
    }
    ArtImage {
        anchors.fill: parent
        source: Config.theme.background ? Config.asset(Config.theme.background) : ""
        fillMode: Image.PreserveAspectCrop
    }
    ArtImage {
        anchors.fill: parent
        visible: Theme.backdrop
        source: Extras.picture.toString() ? "" : bg.backdrop
        fillMode: Image.PreserveAspectCrop
        opacity: 0.12
        decodeScale: 0.25 // at 12% opacity a quarter-size decode reads as a soft blur, and costs 1/16 of the memory
    }
    GamePicture { anchors.fill: parent; shown: bg.backdrop.toString() !== "" || bg.inGames }
}

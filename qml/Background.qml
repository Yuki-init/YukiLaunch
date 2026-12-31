import QtQuick

// The window's background: the theme's gradient, its wallpaper if it has one, and optionally a faint copy of the
// selected game's screenshot.
Rectangle {
    id: bg
    property url backdrop: ""
    property bool inGames: false // a game's own picture shows even if it has no screenshot
    property bool wallpaper: true // false: the layout shows it itself
    gradient: Gradient {
        GradientStop { position: 0; color: Theme.bg2 }
        GradientStop { position: 1; color: Theme.bg }
    }
    readonly property url picture: !wallpaper || width < 1 || height < 1 ? "" : Config.themeWallpaper(width / height, bg.lower)
    readonly property bool lower: Nav.dual && Window.window !== null && Window.window.title.endsWith("bottom")
    ArtImage {
        anchors.fill: parent
        source: !bg.wallpaper ? "" : bg.picture.toString() ? bg.picture : Config.theme.background ? Config.asset(Config.theme.background) : ""
        fillMode: Image.PreserveAspectCrop
        visible: !own.visible || !bg.picture.toString() // a game's own picture takes the preset's place
    }
    Rectangle { // these layouts write straight on it: keep their text readable
        anchors.fill: parent
        visible: bg.picture.toString() !== "" && !own.visible
        color: Theme.bg
        opacity: 0.76
    }
    ArtImage {
        anchors.fill: parent
        visible: Theme.backdrop
        source: Extras.picture.toString() || bg.picture.toString() ? "" : bg.backdrop // one picture is enough
        fillMode: Image.PreserveAspectCrop
        opacity: 0.12
        decodeScale: 0.25 // at 12% opacity a quarter-size decode reads as a soft blur, and costs 1/16 of the memory
    }
    GamePicture { id: own; anchors.fill: parent; shown: bg.backdrop.toString() !== "" || bg.inGames }
}

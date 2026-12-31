import QtQuick
import Yuki

// The user's picture for this screen, the preset's, or the colours' own background with a few soft shapes.
Item {
    id: root
    property url picture
    property bool lower: false
    Background { anchors.fill: parent; wallpaper: false }
    Item {
        anchors.fill: parent
        clip: true
        visible: !art.ready
        Repeater {
            model: [[-0.1, 0.5, 0.75], [0.55, -0.35, 0.8], [0.7, 0.62, 0.5]]
            delegate: Rectangle {
                required property var modelData
                x: root.width * modelData[0]
                y: root.height * modelData[1]
                width: root.width * modelData[2]
                height: width
                radius: width / 2
                color: Theme.accent
                opacity: 0.07
            }
        }
    }
    ArtImage { id: art; anchors.fill: parent; source: root.picture.toString() || root.width < 1 || root.height < 1 ? root.picture : Config.themeWallpaper(root.width / root.height, root.lower); fillMode: Image.PreserveAspectCrop }
}

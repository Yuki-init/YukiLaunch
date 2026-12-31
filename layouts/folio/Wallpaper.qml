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
        Repeater { // the upper screen: rows of raised tiles, each row half a tile further along
            model: root.lower ? 0 : 35
            delegate: Rectangle {
                required property int index
                readonly property real step: root.width / 6
                x: (index % 7 - (Math.floor(index / 7) % 2 ? 0.5 : 0)) * step + step * 0.06
                y: Math.floor(index / 7) * step * 0.94 + step * 0.35
                width: step * 0.88
                height: width
                radius: width * 0.2
                border.color: Qt.alpha(Theme.surface, 0.55)
                border.width: Math.max(1, Units.px(0.3))
                gradient: Gradient {
                    GradientStop { position: 0; color: Qt.alpha(Theme.surface, 0.38) }
                    GradientStop { position: 1; color: Qt.alpha(Theme.surface2, 0.3) }
                }
            }
        }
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

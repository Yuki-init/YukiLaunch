import QtQuick

// The selected game's own background picture (Extras), dimmed so that the text on it stays readable, more so on the
// left and along the bottom, where the text is.
Item {
    id: root
    property bool shown: true
    property real strength: 0.42
    visible: opacity > 0
    opacity: shown && Extras.picture.toString() !== "" ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: 250 } }
    ArtImage {
        anchors.fill: parent
        source: root.shown ? Extras.picture : ""
        fillMode: Image.PreserveAspectCrop
        opacity: root.strength
    }
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: Qt.alpha(Theme.bg, 0.75) }
            GradientStop { position: 0.75; color: Qt.alpha(Theme.bg, 0.1) }
        }
    }
    Rectangle { // the clock
        width: parent.width
        height: parent.height * 0.2
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.alpha(Theme.bg, 0.6) }
            GradientStop { position: 1; color: Qt.alpha(Theme.bg, 0) }
        }
    }
    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: parent.height * 0.35
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.alpha(Theme.bg, 0) }
            GradientStop { position: 1; color: Qt.alpha(Theme.bg, 0.7) }
        }
    }
}

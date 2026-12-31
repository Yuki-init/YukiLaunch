import QtQuick

// A system as a square tile: its logo, or its icon and short name on a colour of its own.
Rectangle {
    id: face
    property int index
    property string name
    property string fullName
    property string logo
    property string icon
    property string kind
    readonly property real u: width / 36 // everything on it grows with it
    readonly property color base: art.ready ? Theme.surface : Theme.tile(index)
    height: width
    gradient: Gradient {
        GradientStop { position: 0; color: Qt.lighter(face.base, 1.14) }
        GradientStop { position: 1; color: face.base }
    }
    ArtImage { id: art; anchors.fill: parent; anchors.margins: Math.round(face.u * 3); source: face.logo }
    Icon {
        visible: !art.ready
        anchors.horizontalCenter: parent.horizontalCenter
        y: parent.height * 0.13
        name: face.icon
        color: "#ffffff"
        size: face.u / Units.u * 17
    }
    YText {
        visible: !art.ready
        anchors.horizontalCenter: parent.horizontalCenter
        y: parent.height * 0.66
        width: parent.width - face.u * 3
        height: parent.height * 0.24
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        text: face.kind === "system" ? face.name.toUpperCase() : face.fullName
        color: "#ffffff"
        size: face.u / Units.u * 6
        font.bold: true
        fontSizeMode: Text.HorizontalFit
        minimumPixelSize: Math.max(1, Math.round(face.u * 3))
    }
}

import QtQuick

// One photo, full screen. Left and right for the next, L1/R1 zoom, confirm starts and stops the slideshow.
Rectangle {
    id: view
    color: "black"
    property bool hint: true
    MouseArea { // tap the sides for the next one, the middle for the hints
        anchors.fill: parent
        onClicked: m => m.x < width * 0.3 ? Media.stepPhoto(-1) : m.x > width * 0.7 ? Media.stepPhoto(1) : (view.hint ? Nav.action("back") : note.restart())
    }
    Image {
        id: img
        readonly property real factor: Media.zoom
        width: view.width * factor
        height: view.height * factor
        x: view.width / 2 - width * Media.panX
        y: view.height / 2 - height * Media.panY
        Behavior on x { NumberAnimation { duration: 140 } }
        Behavior on y { NumberAnimation { duration: 140 } }
        source: Media.photo ? "file://" + encodeURI(Media.photo).replace(/#/g, "%23").replace(/\?/g, "%3F") : ""
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        autoTransform: true // as the camera was held
        cache: false
        retainWhileLoading: true
        // decoded at twice the screen at most: enough for the first zoom step, and little memory for large photos
        sourceSize.width: Units.texture(view.width) * Math.min(2, factor)
        sourceSize.height: Units.texture(view.height) * Math.min(2, factor)
    }
    YText {
        anchors.centerIn: parent
        visible: img.status === Image.Error
        text: "This photo can't be shown"
        color: "white"
        size: 4
    }
    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: Units.px(11)
        color: Theme.shade
        opacity: view.hint ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 200 } }
        HintBar {
            anchors.left: parent.left
            anchors.leftMargin: Units.px(2)
            anchors.verticalCenter: parent.verticalCenter
            hints: [{ key: "accept", text: Media.slideshow ? "Stop" : "Slideshow" }, { key: "pageDown", text: "Zoom" }, { key: "back", text: "Back" }]
        }
        YText {
            anchors.right: parent.right
            anchors.rightMargin: Units.px(3)
            anchors.verticalCenter: parent.verticalCenter
            text: Media.photoNumber + " / " + Media.photoCount
            size: 3
        }
    }
    Timer { id: note; interval: 2500; running: true; onRunningChanged: view.hint = running }
    Connections {
        target: Media
        function onPhotoChanged() { if (!Media.slideshow) note.restart() }
    }
}

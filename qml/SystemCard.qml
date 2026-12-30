import QtQuick

// A system: its logo (an SVG scales to any size) or, without one, its name set in large type.
Rectangle {
    id: card
    property string name
    property string fullName
    property int count
    property string logo
    property string kind: "system"
    property bool current: false
    property real textSize: 5

    radius: Units.px(Theme.radius * 1.5)
    color: current ? Theme.surface2 : Theme.surface
    border.color: current ? Theme.accent : "transparent"
    border.width: Units.px(0.45)

    Icon {
        id: badge
        visible: card.kind !== "system"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: title.top
        anchors.bottomMargin: Units.px(1.5)
        name: card.kind === "favorites" ? "star" : card.kind === "collection" ? "collection" : "clock"
        color: card.kind === "favorites" ? Theme.favorite : Theme.accent
        size: card.textSize * 1.6
    }
    ArtImage {
        id: logoImg
        visible: card.logo !== ""
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -parent.height * 0.06
        width: parent.width * 0.78
        height: parent.height * 0.5
        source: card.logo
    }
    YText {
        id: title
        visible: card.logo === ""
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -parent.height * 0.06
        width: parent.width * 0.86
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.WordWrap
        maximumLineCount: 3
        text: card.fullName
        size: card.textSize
        font.bold: true
        lineHeight: 0.92
    }
    YText {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: parent.height * 0.08
        text: card.count === 1 ? "1 game" : card.count + " games"
        size: card.textSize * 0.62
        muted: true
    }
}

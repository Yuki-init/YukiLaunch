import QtQuick

Rectangle {
    anchors.horizontalCenter: parent.horizontalCenter
    anchors.bottom: parent.bottom
    anchors.bottomMargin: Units.px(13)
    width: Math.min(t.implicitWidth + Units.px(8), parent.width * 0.9)
    height: Units.px(9)
    radius: height / 2
    color: Theme.surface2
    border.color: Theme.accent
    border.width: Units.px(0.3)
    opacity: Nav.toast !== "" ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: 150 } }
    YText {
        id: t
        anchors.centerIn: parent
        width: Math.min(implicitWidth, parent.parent.width * 0.9 - Units.px(8))
        text: Nav.toast
        size: 3.4
    }
}

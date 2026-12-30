import QtQuick

// The menu, and the settings and the search over it. A theme that replaces a whole screen gets them all with this one component.
Item {
    anchors.fill: parent
    Rectangle {
        id: overlay
        anchors.fill: parent
        color: Theme.shade
        visible: opacity > 0
        opacity: Nav.menuOpen ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 120 } }

        MouseArea { anchors.fill: parent; onClicked: Nav.action("back") }

        Rectangle {
            id: panel
            anchors.centerIn: parent
            width: Math.min(parent.width * 0.86, Units.px(70))
            height: col.height + Units.px(6)
            radius: Units.px(Theme.radius * 1.5)
            color: Theme.surface
            border.color: Theme.surface2
            border.width: Units.px(0.3)
            MouseArea { anchors.fill: parent } // keeps taps on the panel from closing it

            Column {
                id: col
                anchors.centerIn: parent
                width: parent.width - Units.px(6)
                spacing: Units.px(0.6)
                Repeater {
                    model: Nav.menuItems
                    delegate: Rectangle {
                        required property var modelData
                        required property int index
                        width: col.width
                        height: Units.px(9)
                        radius: Units.px(Theme.radius)
                        color: index === Nav.menuIndex ? Theme.selection : "transparent"
                        YText {
                            anchors.verticalCenter: parent.verticalCenter
                            x: Units.px(3)
                            width: parent.width - 2 * x
                            text: modelData.text
                            size: 4
                            font.bold: index === Nav.menuIndex
                        }
                        MouseArea { anchors.fill: parent; onClicked: Nav.activateMenu(index) }
                    }
                }
            }
        }
    }
    Loader { // only in memory while it is open
        anchors.fill: parent
        active: Settings.open
        sourceComponent: SettingsPage {}
    }
    Loader {
        anchors.fill: parent
        active: Search.open
        sourceComponent: SearchPage {}
    }
}

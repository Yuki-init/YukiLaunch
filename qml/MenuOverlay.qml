import QtQuick

// The menu, the settings, the search, the store and the media pages. A theme that replaces a whole screen gets them all with
// this one component.
Item {
    id: menus
    property Component settingsPage: SettingsPage {} // a layout can bring its own
    anchors.fill: parent
    Rectangle {
        id: overlay
        z: 1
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
            height: list.height + Units.px(6)
            radius: Units.px(Theme.radius * 1.5)
            color: Theme.surface
            border.color: Theme.surface2
            border.width: Units.px(0.3)
            MouseArea { anchors.fill: parent } // keeps taps on the panel from closing it

            ListView { // scrolls where the entries are more than the screen is high
                id: list
                readonly property real rowH: Units.px(9.6)
                anchors.centerIn: parent
                width: parent.width - Units.px(6)
                height: Math.min(contentHeight, Math.floor((overlay.height - Units.px(12)) / rowH) * rowH)
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: Nav.menuItems
                currentIndex: Nav.menuIndex
                highlightRangeMode: ListView.ApplyRange
                preferredHighlightBegin: rowH
                preferredHighlightEnd: Math.max(rowH, height - rowH)
                highlightMoveDuration: 90
                highlightMoveVelocity: -1
                delegate: Item {
                    id: entry
                    required property var modelData
                    required property int index
                    readonly property bool current: index === Nav.menuIndex
                    width: list.width
                    height: list.rowH
                    Rectangle {
                        width: parent.width
                        height: Units.px(9)
                        radius: Units.px(Theme.radius)
                        color: entry.current ? Theme.selection : "transparent"
                        YText {
                            anchors.verticalCenter: parent.verticalCenter
                            x: Units.px(3)
                            width: parent.width - 2 * x
                            text: entry.modelData.text
                            size: 4
                            font.bold: entry.current
                        }
                        MouseArea { anchors.fill: parent; onClicked: Nav.activateMenu(entry.index) }
                    }
                }
            }
            Icon { // more above or below
                visible: list.contentHeight > list.height + 1 && !list.atYEnd
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                name: "back"
                rotation: -90
                color: Theme.accent
                size: 2.6
            }
            Icon {
                visible: !list.atYBeginning
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                name: "back"
                rotation: 90
                color: Theme.accent
                size: 2.6
            }
        }
    }
    Loader { // under the menu: Start works from here too
        anchors.fill: parent
        active: Media.open
        sourceComponent: MediaPage {}
    }
    Loader {
        anchors.fill: parent
        active: Media.photo !== ""
        sourceComponent: PhotoView {}
    }
    Loader { // only in memory while it is open
        z: 2
        anchors.fill: parent
        active: Settings.open
        sourceComponent: menus.settingsPage
    }
    Loader {
        anchors.fill: parent
        active: Search.open
        sourceComponent: SearchPage {}
    }
    Loader {
        anchors.fill: parent
        active: Store.open
        sourceComponent: StorePage {}
    }
}

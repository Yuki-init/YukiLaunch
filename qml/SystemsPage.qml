import QtQuick

// Single screen, systems: a carousel of system cards.
Item {
    id: page
    readonly property real cardW: Units.px(Units.shape === "square" || Units.shape === "tall" ? 54 : 44)
    readonly property real cardH: Units.px(46)

    Row {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: Units.px(4)
        spacing: Units.px(1.6)
        Icon { name: "yuki"; color: Theme.accent; size: 5; anchors.verticalCenter: parent.verticalCenter }
        YText { text: "YukiLaunch"; size: 4; font.bold: true; anchors.verticalCenter: parent.verticalCenter }
    }
    StatusBar {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: Units.px(4)
        anchors.topMargin: Units.px(4.6)
    }

    ListView {
        id: carousel
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: -Units.px(5)
        width: parent.width
        height: page.cardH
        orientation: ListView.Horizontal
        model: Nav.systems
        currentIndex: Nav.systemIndex
        spacing: Units.px(2)
        highlightRangeMode: ListView.StrictlyEnforceRange
        preferredHighlightBegin: (width - page.cardW) / 2
        preferredHighlightEnd: (width + page.cardW) / 2
        highlightMoveDuration: 200
        highlightMoveVelocity: -1
        boundsBehavior: Flickable.StopAtBounds
        onMovementEnded: Nav.selectSystem(currentIndex)
        Component.onCompleted: positionViewAtIndex(currentIndex, ListView.Center)
        delegate: SystemCard {
            id: card
            required property int index
            required name
            required fullName
            required count
            required logo
            required kind
            width: page.cardW
            height: page.cardH
            current: ListView.isCurrentItem
            scale: current ? 1 : 0.84
            opacity: current ? 1 : 0.5
            textSize: 5.4
            Behavior on scale { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
            Behavior on opacity { NumberAnimation { duration: 160 } }
            TapHandler {
                onTapped: card.index === Nav.systemIndex ? Nav.openSystem(card.index) : Nav.selectSystem(card.index)
            }
        }
    }

    Column {
        anchors.top: carousel.bottom
        anchors.topMargin: Units.px(4)
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: Units.px(0.8)
        YText {
            anchors.horizontalCenter: parent.horizontalCenter
            text: Nav.system.fullName || ""
            size: 5
            font.bold: true
        }
        YText {
            anchors.horizontalCenter: parent.horizontalCenter
            text: (Nav.system.maker ? Nav.system.maker + "  ·  " : "") + (Nav.systemIndex + 1) + " / " + Library.systemCount
            size: 3
            muted: true
        }
    }

    HintBar {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: Units.px(3)
        hints: [{ key: "accept", text: "Open" }, { key: "pageDown", text: "Group" }, { key: "menu", text: "Menu" }]
    }
}

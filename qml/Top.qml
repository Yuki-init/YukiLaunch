import QtQuick

// Dual screen, top: what is selected on the bottom screen, large. Display only.
Window {
    id: win
    color: Theme.bg

    Background {
        anchors.fill: parent
        inGames: Nav.view === "games"
        backdrop: Nav.view === "games" ? (Nav.game.shot || "") : ""
    }
    StatusBar {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: Units.px(3.5)
        z: 1
    }

    // systems: the selected system, as a big card, with its neighbours peeking in
    Item {
        anchors.fill: parent
        opacity: Nav.view === "systems" ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
        Row {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: Units.px(4)
            spacing: Units.px(1.6)
            Icon { name: "yuki"; color: Theme.accent; size: 5; anchors.verticalCenter: parent.verticalCenter }
            YText { text: "YukiLaunch"; size: 4; font.bold: true; anchors.verticalCenter: parent.verticalCenter }
        }
        SystemCard {
            anchors.centerIn: parent
            anchors.verticalCenterOffset: Units.px(2)
            width: Units.px(64)
            height: Units.px(56)
            current: true
            name: Nav.system.name || ""
            fullName: Nav.system.fullName || ""
            count: Nav.system.count || 0
            logo: Nav.system.logo || ""
            kind: Nav.system.kind || "system"
            textSize: 7
        }
        YText {
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottomMargin: Units.px(4)
            text: (Nav.system.maker ? Nav.system.maker + "  ·  " : "") + (Nav.systemIndex + 1) + " / " + Library.systemCount
            size: 3
            muted: true
        }
    }

    GameDetails {
        anchors.fill: parent
        anchors.margins: Units.px(5)
        anchors.topMargin: Units.px(11)
        horizontal: Units.aspect >= 1.2
        opacity: Nav.view === "games" ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
    }
    YText {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: Units.px(4)
        visible: Nav.view === "games"
        text: Nav.system.fullName || ""
        size: 3.6
        color: Theme.accent
        font.bold: true
    }

    StateOverlay { detail: false }
    LaunchOverlay {}
    Rectangle { // dims while the menu is open below
        anchors.fill: parent
        color: Theme.shade
        opacity: Nav.menuOpen ? 0.7 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 120 } }
    }
    Rectangle { // settings below: what the selected one does
        anchors.fill: parent
        color: Theme.bg
        visible: Settings.open
        Column {
            anchors.centerIn: parent
            width: parent.width * 0.8
            spacing: Units.px(3)
            YText {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: Settings.label
                size: 6.5
                font.bold: true
            }
            YText {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: Settings.description
                size: 4.4
                muted: true
            }
        }
    }
    Rectangle { // the store below: the selected game, large
        anchors.fill: parent
        color: Theme.bg
        visible: Store.open
        StoreDetails {
            anchors.fill: parent
            anchors.margins: Units.px(5)
            horizontal: true
            visible: Store.page === "games" && Store.game.id !== undefined
        }
        Column {
            anchors.centerIn: parent
            width: parent.width * 0.8
            spacing: Units.px(3)
            visible: Store.page !== "games"
            YText { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: "Game store"; size: 6.5; font.bold: true }
            YText { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; size: 4.4; muted: true
                    text: "The games of your own RomM server, to download to this device." }
        }
    }
}

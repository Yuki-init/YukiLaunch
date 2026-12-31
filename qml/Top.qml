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
    Item { // what is open, and the clock
        id: header
        x: Units.px(5)
        width: parent.width - 2 * x
        height: Units.px(13)
        Icon { id: mark; anchors.verticalCenter: parent.verticalCenter; name: Nav.view === "games" ? Nav.system.icon || "gamepad" : "yuki"; size: 5.4
               color: Nav.view === "games" ? Theme.text : Theme.accent }
        YText {
            anchors.left: mark.right
            anchors.leftMargin: Units.px(2.4)
            anchors.right: status.left
            anchors.rightMargin: Units.px(3)
            anchors.verticalCenter: parent.verticalCenter
            text: Nav.view === "games" ? Nav.system.fullName || "" : "YukiLaunch"
            size: 4.6
        }
        StatusBar { id: status; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter }
    }
    Rectangle { x: Units.px(3); y: header.height; width: parent.width - 2 * x; height: Math.max(1, Units.px(0.25)); color: Theme.dim; opacity: 0.7 }

    Item { // systems: the selected one's tile, large, and what is in it
        anchors.fill: parent
        anchors.topMargin: header.height
        opacity: Nav.view === "systems" ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
        SystemTile {
            id: tile
            x: Units.px(8)
            anchors.verticalCenter: parent.verticalCenter
            width: Units.px(52)
            index: Nav.systemIndex
            name: Nav.system.name || ""
            fullName: Nav.system.fullName || ""
            logo: Nav.system.logo || ""
            icon: Nav.system.icon || ""
            kind: Nav.system.kind || "system"
        }
        Column {
            anchors.left: tile.right
            anchors.leftMargin: Units.px(6)
            anchors.right: parent.right
            anchors.rightMargin: Units.px(6)
            anchors.verticalCenter: parent.verticalCenter
            spacing: Units.px(2.4)
            YText { width: parent.width; text: Nav.system.fullName || ""; size: 5.8; wrapMode: Text.WordWrap; maximumLineCount: 4 }
            YText { width: parent.width; visible: text !== ""; text: Nav.system.maker || ""; size: 4; color: Theme.accent }
            YText { width: parent.width; text: (Nav.system.count || 0) + (Nav.system.count === 1 ? " game" : " games"); size: 4; muted: true }
            Row {
                visible: (Nav.system.favorites || 0) > 0 && Nav.system.kind === "system"
                spacing: Units.px(1.4)
                Icon { anchors.verticalCenter: parent.verticalCenter; name: "star"; color: Theme.favorite; size: 4 }
                YText { anchors.verticalCenter: parent.verticalCenter; text: Nav.system.favorites || 0; size: 4; muted: true }
            }
        }
    }

    GameDetails {
        anchors.fill: parent
        anchors.margins: Units.px(5)
        anchors.topMargin: header.height + Units.px(4)
        horizontal: Units.aspect >= 1.2
        opacity: Nav.view === "games" ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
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

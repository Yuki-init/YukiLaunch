import QtQuick
import Yuki

// Spotlight: a row of small rounded tiles along the top, the selected one large at its left end with its name beside it,
// over the game's picture filling the screen. Under that its title, a Play button, and cards with what is known of it.
// Left and right change the game, up and down jump by letter, L2/R2 change the system. The systems page is the same row
// with the systems in it.
Window {
    id: win
    color: Theme.bg
    Component.onCompleted: { Nav.systemColumns = 1; Nav.gameColumns = 1; Nav.gameHorizontal = true }
    readonly property real margin: Units.px(Units.aspect >= 1.5 ? 11 : 5)
    readonly property bool games: Nav.view === "games"
    readonly property real tile: Units.px(11)
    readonly property real big: Units.px(17.5)
    readonly property real gap: Units.px(1.2)
    readonly property bool pictured: games && Theme.backdrop && art.ready

    Background { anchors.fill: parent }
    Item { // the game's picture over the whole screen, darker along the top, the left and the bottom, where the text is
        anchors.fill: parent
        opacity: win.pictured ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 260 } }
        ArtImage {
            id: art
            anchors.fill: parent
            source: !win.games || !Theme.backdrop ? "" : Extras.picture.toString() || (Nav.game.media && Nav.game.media.fanart) || Nav.game.shot || ""
            fillMode: Image.PreserveAspectCrop
        }
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Qt.alpha(Theme.bg, 0.8) }
                GradientStop { position: 0.45; color: Qt.alpha(Theme.bg, 0.4) }
                GradientStop { position: 0.85; color: Qt.alpha(Theme.bg, 0) }
            }
        }
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.alpha(Theme.bg, 0.85) }
                GradientStop { position: 0.32; color: Qt.alpha(Theme.bg, 0.25) }
                GradientStop { position: 0.55; color: Qt.alpha(Theme.bg, 0.2) }
                GradientStop { position: 1; color: Qt.alpha(Theme.bg, 0.92) }
            }
        }
    }

    Row { // Games and the media there is; in a system, its name
        id: tabs
        x: win.margin
        y: Units.px(2.6)
        height: Units.px(7)
        spacing: Units.px(5)
        YText {
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, tools.x - tabs.x - Units.px(4))
            text: win.games ? Nav.system.fullName || "" : "Games"
            size: 4.2
            font.weight: Font.DemiBold
        }
        Repeater {
            model: win.games ? [] : Media.kinds
            delegate: YText {
                required property var modelData
                anchors.verticalCenter: parent.verticalCenter
                text: modelData.label
                size: 4.2
                opacity: 0.6
                TapHandler { onTapped: Nav.run("media:" + modelData.id) }
            }
        }
    }
    Row {
        id: tools
        anchors.right: parent.right
        anchors.rightMargin: win.margin
        y: tabs.y
        height: tabs.height
        spacing: Units.px(3.4)
        Icon { visible: Player.music; anchors.verticalCenter: parent.verticalCenter; name: Player.paused ? "pause" : "music"; size: 4 }
        Icon { visible: Config.store; anchors.verticalCenter: parent.verticalCenter; name: "store"; size: 4.6; TapHandler { margin: Units.px(1.6); onTapped: Nav.run("store") } }
        Icon { anchors.verticalCenter: parent.verticalCenter; name: "search"; size: 4.4; TapHandler { margin: Units.px(1.6); onTapped: Nav.run("search") } }
        Icon { anchors.verticalCenter: parent.verticalCenter; name: "sliders"; size: 4.4; TapHandler { margin: Units.px(1.6); onTapped: Nav.run("settings") } }
        Battery { visible: Device.battery >= 0; anchors.verticalCenter: parent.verticalCenter }
        YText { anchors.verticalCenter: parent.verticalCenter; text: Device.time; size: 4.2 }
    }

    component Strip: ListView { // the selected tile stays at the left end, the others pass under it
        width: win.width
        y: Units.px(11.5)
        height: win.big + Units.px(2)
        orientation: ListView.Horizontal
        highlightRangeMode: ListView.StrictlyEnforceRange
        preferredHighlightBegin: win.margin
        preferredHighlightEnd: win.margin + win.tile + win.gap
        highlightMoveDuration: 170
        highlightMoveVelocity: -1
        boundsBehavior: Flickable.StopAtBounds
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
        Component.onCompleted: positionViewAtIndex(currentIndex, ListView.SnapPosition)
    }
    component Tile: Item {
        id: slot
        property int at
        property int selected
        readonly property bool current: at === selected
        default property alias content: face.data
        signal tapped()
        width: win.tile + win.gap
        height: win.tile
        z: current ? 1 : 0
        Rectangle { // the outline, a little away from the tile
            anchors.fill: face
            anchors.margins: -Units.px(0.9)
            visible: slot.current
            radius: face.radius + Units.px(0.9)
            color: "transparent"
            border.color: Theme.text
            border.width: Math.max(1, Units.px(0.35))
        }
        Rectangle {
            id: face
            x: Units.px(slot.current ? 0.9 : 0) + (slot.at > slot.selected ? win.big - win.tile + Units.px(1.8) : 0) // past the large one
            y: Units.px(0.9)
            width: slot.current ? win.big : win.tile
            height: width
            radius: width * 0.13
            color: slot.current ? Theme.surface2 : Qt.alpha(Theme.surface, 0.85)
            clip: true
            Behavior on width { NumberAnimation { duration: 170; easing.type: Easing.OutCubic } }
            Behavior on x { NumberAnimation { duration: 170; easing.type: Easing.OutCubic } }
            TapHandler { onTapped: slot.tapped() }
        }
    }

    Strip {
        model: Nav.games
        currentIndex: Nav.gameIndex
        opacity: win.games ? 1 : 0
        enabled: win.games
        onMovementEnded: Nav.selectGame(currentIndex)
        delegate: Tile {
            id: g
            required property int index
            required property string name
            required property url cover
            required property bool favorite
            at: index
            selected: Nav.gameIndex
            onTapped: current ? Nav.launchGame(index) : Nav.selectGame(index)
            ArtImage {
                id: picture
                anchors.fill: parent
                anchors.margins: Units.px(0.3)
                source: g.cover
                fillMode: Image.PreserveAspectCrop
            }
            YText {
                anchors.fill: parent
                anchors.margins: Units.px(0.9)
                visible: !picture.ready
                text: g.name
                size: g.current ? 2.8 : 2.1
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            Icon {
                visible: g.favorite
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: Units.px(0.6)
                name: "star"
                color: Theme.favorite
                size: 2.6
            }
        }
    }
    Strip {
        model: Nav.systems
        currentIndex: Nav.systemIndex
        opacity: win.games ? 0 : 1
        enabled: !win.games
        onMovementEnded: Nav.selectSystem(currentIndex)
        delegate: Tile {
            id: s
            required property int index
            required property string name
            required property string logo
            required property string icon
            required property string kind
            at: index
            selected: Nav.systemIndex
            onTapped: current ? Nav.openSystem(index) : Nav.selectSystem(index)
            ArtImage {
                id: logoArt
                anchors.fill: parent
                anchors.margins: Units.px(1.2)
                source: s.logo
            }
            Icon {
                visible: !logoArt.ready
                anchors.horizontalCenter: parent.horizontalCenter
                y: s.kind === "system" ? parent.height * 0.17 : (parent.height - height) / 2
                name: s.icon
                color: s.kind === "favorites" ? Theme.favorite : Theme.text
                size: parent.height / Units.u * 0.44
            }
            YText { // several systems look alike
                visible: !logoArt.ready && s.kind === "system"
                anchors.horizontalCenter: parent.horizontalCenter
                y: parent.height * 0.67
                width: Math.min(implicitWidth, parent.width - Units.px(1))
                text: s.name.toUpperCase()
                size: s.current ? 3 : 2.1
                font.bold: true
            }
        }
    }
    YText { // beside the large tile, under the small ones
        id: beside
        x: win.margin + win.big + Units.px(3.4)
        y: Units.px(11.5) + win.tile + Units.px(2)
        width: win.width - x - win.margin
        text: win.games ? Nav.game.name || "" : Nav.system.fullName || ""
        size: 3.8
    }

    // --- the selected system or game
    ArtImage { // no picture for the screen: the box, on the right
        visible: win.games && !win.pictured
        anchors.right: parent.right
        anchors.rightMargin: win.margin
        y: Units.px(35)
        width: win.width * 0.3
        height: cards.y - y - Units.px(3)
        horizontalAlignment: Image.AlignRight
        source: visible ? Nav.game.cover || "" : ""
    }
    Column {
        x: win.margin
        anchors.bottom: cards.top
        anchors.bottomMargin: Units.px(3)
        width: win.width * 0.62
        spacing: Units.px(2)
        ArtImage { // the game's own logo, where there is one
            id: marquee
            visible: ready
            width: Units.px(48)
            height: ready ? Units.px(18) : 0
            horizontalAlignment: Image.AlignLeft
            verticalAlignment: Image.AlignBottom
            source: win.games ? Nav.game.marquee || "" : ""
        }
        YText {
            visible: !marquee.ready
            width: parent.width
            text: win.games ? Nav.game.name || "" : Nav.system.fullName || ""
            size: 7
            font.weight: Font.DemiBold
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            lineHeight: 0.95
        }
        YText {
            width: parent.width
            visible: text !== ""
            text: win.games ? [Nav.game.year, Nav.game.developer, Nav.game.genre].filter(s => s).join("  ·  ") : Nav.system.maker || ""
            size: 3.3
            opacity: 0.85
        }
        Row {
            spacing: Units.px(2)
            Rectangle { // Play
                width: play.width + Units.px(12)
                height: Units.px(8.4)
                radius: height / 2
                color: Theme.text
                Row {
                    id: play
                    anchors.centerIn: parent
                    spacing: Units.px(1.6)
                    Icon { visible: win.games; anchors.verticalCenter: parent.verticalCenter; name: "play"; color: Theme.bg; size: 3.4 }
                    YText { anchors.verticalCenter: parent.verticalCenter; text: win.games ? "Play" : "Open"; color: Theme.bg; size: 3.8; font.weight: Font.DemiBold }
                }
                TapHandler { onTapped: Nav.action("accept") }
            }
            Rectangle { // more
                width: Units.px(8.4)
                height: width
                radius: height / 2
                color: Qt.alpha(Theme.surface2, 0.85)
                Row {
                    anchors.centerIn: parent
                    spacing: Units.px(0.8)
                    Repeater { model: 3; Rectangle { width: Units.px(0.9); height: width; radius: width / 2; color: Theme.text } }
                }
                TapHandler { onTapped: Nav.action("menu") }
            }
        }
    }

    Row { // as many cards as there is room for
        id: cards
        x: win.margin
        anchors.bottom: hints.top
        anchors.bottomMargin: Units.px(1.5)
        height: Units.px(17)
        spacing: Units.px(2)
        readonly property var facts: win.games
            ? [["Played", Nav.game.playTime], ["Last played", Nav.game.lastPlayed], ["Rating", Nav.game.rating >= 0 ? Math.round(Nav.game.rating * 10) / 2 + " / 5" : ""],
               ["Players", Nav.game.players], ["Publisher", Nav.game.publisher]].filter(f => f[1])
            : [["Games", String(Nav.system.count || 0)], ["Favorites", String(Nav.system.favorites || 0)]]
        readonly property real room: win.width - 2 * win.margin
        readonly property real about: win.games && Nav.game.desc ? Math.min(room, Units.px(62)) : 0
        component Card: Rectangle {
            property string head
            height: cards.height
            radius: Units.px(Theme.radius)
            color: Qt.alpha(Theme.surface, 0.82)
            YText { x: Units.px(2); y: Units.px(1.8); width: parent.width - 2 * x; text: parent.head; size: 2.8; muted: true }
        }
        Card {
            visible: cards.about > 0
            width: cards.about
            head: "About"
            YText {
                x: Units.px(2)
                y: Units.px(5.6)
                width: parent.width - 2 * x
                height: parent.height - y - Units.px(1.2)
                text: Nav.game.desc || ""
                size: 2.8
                wrapMode: Text.WordWrap
            }
        }
        Repeater {
            model: cards.facts
            delegate: Card {
                id: fact
                required property var modelData
                required property int index
                width: Units.px(26)
                visible: (cards.about ? cards.about + cards.spacing : 0) + (index + 1) * (width + cards.spacing) - cards.spacing <= cards.room + 1
                head: modelData[0]
                YText {
                    x: Units.px(2)
                    y: Units.px(6.6)
                    width: parent.width - 2 * x
                    text: fact.modelData[1]
                    size: 4.4
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: Math.round(Units.u * 2.6)
                }
            }
        }
    }
    YText {
        anchors.right: parent.right
        anchors.rightMargin: win.margin
        anchors.verticalCenter: hints.verticalCenter
        visible: x > hints.x + hints.width + Units.px(2) // not where the hints need the width
        text: win.games ? (Nav.gameCount ? Nav.gameIndex + 1 : 0) + "/" + Nav.gameCount : (Nav.systemIndex + 1) + "/" + Library.systemCount
        size: 3
        muted: true
    }
    HintBar {
        id: hints
        x: win.margin
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Units.px(1)
        hints: win.games ? [{ key: "accept", text: "Launch" }, { key: "back", text: "Back" },
                            { key: "favorite", text: Nav.game.favorite ? "Unfavorite" : "Favorite" }, { key: "menu", text: "Menu" }]
                         : [{ key: "accept", text: "Open" }, { key: "menu", text: "Menu" }]
    }
    StateOverlay {}
    MenuOverlay {}
    Toast {}
    LaunchOverlay {}
}

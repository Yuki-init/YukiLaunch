import QtQuick
import Yuki

// Spotlight: a row of games along the top, and the selected one large under it. Left and right change the game, up and
// down jump by letter, L2/R2 change the system. The systems page is the same row with the systems in it.
Window {
    id: win
    color: Theme.bg
    Component.onCompleted: { Nav.systemColumns = 1; Nav.gameColumns = 1; Nav.gameHorizontal = true }
    readonly property real margin: Units.px(5)
    readonly property bool games: Nav.view === "games"
    readonly property bool wide: Units.aspect >= 1.2
    readonly property real tile: Units.px(15)

    Background { anchors.fill: parent }
    Item { // the game's picture over the whole screen, fading out towards the text
        anchors.fill: parent
        visible: Theme.backdrop
        opacity: win.games ? 0.45 : 0
        Behavior on opacity { NumberAnimation { duration: 200 } }
        ArtImage {
            anchors.fill: parent
            source: Extras.picture.toString() || (Nav.game.media && Nav.game.media.fanart) || Nav.game.shot || ""
            fillMode: Image.PreserveAspectCrop
            decodeScale: 0.5
        }
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.alpha(Theme.bg, 0.75) }
                GradientStop { position: 0.3; color: Qt.alpha(Theme.bg, 0.35) }
                GradientStop { position: 1; color: Theme.bg }
            }
        }
    }

    YText {
        id: head
        x: win.margin
        y: Units.px(3.4)
        width: status.x - x - Units.px(3)
        text: win.games ? Nav.system.fullName || "" : "YukiLaunch"
        size: 4
        font.bold: true
    }
    StatusBar {
        id: status
        anchors.right: parent.right
        anchors.rightMargin: win.margin
        anchors.verticalCenter: head.verticalCenter
    }

    component Strip: ListView {
        width: win.width
        y: Units.px(12)
        height: Units.px(20)
        orientation: ListView.Horizontal
        spacing: Units.px(2)
        leftMargin: win.margin
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: win.margin
        preferredHighlightEnd: win.margin + win.tile * 1.3
        highlightMoveDuration: 150
        highlightMoveVelocity: -1
        boundsBehavior: Flickable.StopAtBounds
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
        Component.onCompleted: positionViewAtIndex(currentIndex, ListView.SnapPosition)
    }
    component Tile: Rectangle {
        property bool current: false
        width: current ? win.tile * 1.3 : win.tile
        height: width
        radius: Units.px(Theme.radius * 1.5)
        color: current ? Theme.surface2 : Theme.surface
        border.color: current ? Theme.accent : "transparent"
        border.width: Units.px(0.5)
        Behavior on width { NumberAnimation { duration: 130; easing.type: Easing.OutCubic } }
    }

    Strip {
        model: Nav.games
        currentIndex: Nav.gameIndex
        opacity: win.games ? 1 : 0
        delegate: Tile {
            id: g
            required property int index
            required property string name
            required property url cover
            required property bool favorite
            current: index === Nav.gameIndex
            ArtImage {
                id: art
                anchors.fill: parent
                anchors.margins: Units.px(1)
                source: g.cover
            }
            YText {
                anchors.fill: parent
                anchors.margins: Units.px(1.4)
                visible: !art.ready
                text: g.name
                size: 2.6
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            Icon {
                visible: g.favorite
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: Units.px(0.8)
                name: "star"
                color: Theme.favorite
                size: 2.8
            }
            TapHandler { onTapped: g.current ? Nav.launchGame(g.index) : Nav.selectGame(g.index) }
        }
    }
    Strip {
        model: Nav.systems
        currentIndex: Nav.systemIndex
        opacity: win.games ? 0 : 1
        delegate: Tile {
            id: s
            required property int index
            required property string name
            required property string logo
            required property string icon
            required property string kind
            current: index === Nav.systemIndex
            ArtImage {
                id: logoArt
                anchors.fill: parent
                anchors.margins: Units.px(1.6)
                source: s.logo
            }
            Icon {
                visible: !logoArt.ready
                anchors.centerIn: parent
                name: s.icon
                color: s.kind === "favorites" ? Theme.favorite : Theme.accent
                size: s.current ? 9 : 7
            }
            TapHandler { onTapped: s.current ? Nav.openSystem(s.index) : Nav.selectSystem(s.index) }
        }
    }

    // --- the selected system or game
    Item {
        x: win.margin
        anchors.top: parent.top
        anchors.topMargin: Units.px(37)
        width: win.width - 2 * win.margin
        anchors.bottom: hints.top
        ArtImage {
            id: hero
            visible: win.games
            anchors.right: parent.right
            width: win.wide ? parent.width * 0.42 : parent.width * 0.38
            height: parent.height - Units.px(2)
            verticalAlignment: Image.AlignTop
            horizontalAlignment: Image.AlignRight
            source: Nav.game.hero || ""
        }
        Column {
            id: text
            width: win.games && hero.ready ? parent.width - hero.width - Units.px(4) : parent.width
            spacing: Units.px(1.2)
            YText {
                width: parent.width
                text: win.games ? Nav.game.name || "" : Nav.system.fullName || ""
                size: 6.2
                font.bold: true
                wrapMode: Text.WordWrap
                maximumLineCount: 2
                lineHeight: 0.95
            }
            YText {
                width: parent.width
                text: win.games ? [Nav.game.year, Nav.game.developer, Nav.system.kind !== "system" ? Nav.game.systemName : ""].filter(s => s).join("  ·  ")
                                : (Nav.system.count || 0) + (Nav.system.count === 1 ? " game" : " games")
                visible: text !== ""
                size: 3.4
                color: Theme.accent
            }
            YText {
                width: parent.width
                text: win.games ? [Nav.game.genre, Nav.game.rating >= 0 ? "Rated " + Math.round(Nav.game.rating * 10) / 2 + "/5" : ""].filter(s => s).join("  ·  ") : ""
                visible: text !== ""
                size: 3.1
                muted: true
            }
        }
        YText {
            anchors.top: text.bottom
            anchors.topMargin: Units.px(2)
            anchors.bottom: parent.bottom
            width: text.width
            visible: win.games && height > Units.px(4)
            text: Nav.game.desc || ""
            size: 3.2
            muted: true
            wrapMode: Text.WordWrap
            lineHeight: 1.08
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
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: Units.px(2)
        hints: win.games ? [{ key: "accept", text: "Launch" }, { key: "back", text: "Back" },
                            { key: "favorite", text: Nav.game.favorite ? "Unfavorite" : "Favorite" }, { key: "menu", text: "Menu" }]
                         : [{ key: "accept", text: "Open" }, { key: "menu", text: "Menu" }]
    }
    StateOverlay {}
    MenuOverlay {}
    Toast {}
    LaunchOverlay {}
}

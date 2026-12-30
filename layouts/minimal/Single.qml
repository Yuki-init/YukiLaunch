import QtQuick
import Yuki

// Minimal: two plain lists, systems and then games, with the selected game's picture beside them. No boxes and hardly
// any movement: the lightest layout, for small screens and little memory.
Window {
    id: win
    color: Theme.bg
    Component.onCompleted: { Nav.systemColumns = 1; Nav.gameColumns = 1; Nav.gameHorizontal = false }
    readonly property real margin: Units.px(6)
    readonly property bool games: Nav.view === "games"
    readonly property bool art: hero.ready && games
    readonly property real rowH: Units.px(7.6)

    YText {
        id: head
        x: win.margin
        y: Units.px(4)
        width: status.x - x - Units.px(3)
        text: win.games ? Nav.system.fullName || "" : "YukiLaunch"
        size: 3.6
        muted: true
    }
    StatusBar {
        id: status
        anchors.right: parent.right
        anchors.rightMargin: win.margin
        anchors.verticalCenter: head.verticalCenter
    }

    component Plain: ListView {
        id: list
        x: win.margin
        y: Units.px(12)
        width: win.art ? win.width * 0.58 : win.width - 2 * win.margin
        height: win.height - y - Units.px(11)
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        highlightRangeMode: ListView.StrictlyEnforceRange
        preferredHighlightBegin: Math.round(height * 0.42)
        preferredHighlightEnd: preferredHighlightBegin + win.rowH
        highlightMoveDuration: 90
        highlightMoveVelocity: -1
        Component.onCompleted: positionViewAtIndex(currentIndex, ListView.SnapPosition)
    }
    component Line: Item {
        id: line
        property string text
        property string note
        property bool current: false
        property bool favorite: false
        width: ListView.view ? ListView.view.width : 0
        height: win.rowH
        // fainter the further from the selected one
        readonly property int away: ListView.view ? Math.abs(index - ListView.view.currentIndex) : 0
        opacity: current ? 1 : Math.max(0.35, 0.8 - away * 0.09)
        YText {
            id: label
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, line.width - noteText.width - (star.visible ? star.width : 0) - Units.px(4))
            text: line.text
            size: line.current ? 4.6 : 3.8
            font.bold: line.current
            color: line.current ? Theme.accent : Theme.text
        }
        Icon {
            id: star
            visible: line.favorite
            anchors.left: label.right
            anchors.leftMargin: Units.px(1.4)
            anchors.verticalCenter: parent.verticalCenter
            name: "star"
            color: Theme.favorite
            size: 2.4
        }
        YText {
            id: noteText
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: line.note
            size: 3
            muted: true
        }
    }

    Plain {
        visible: !win.games
        model: Nav.systems
        currentIndex: Nav.systemIndex
        onMovementEnded: Nav.selectSystem(currentIndex)
        delegate: Line {
            required property int index
            required property string fullName
            required property int count
            text: fullName
            note: count
            current: index === Nav.systemIndex
            TapHandler { onTapped: index === Nav.systemIndex ? Nav.openSystem(index) : Nav.selectSystem(index) }
        }
    }
    Plain {
        visible: win.games
        model: Nav.games
        currentIndex: Nav.gameIndex
        onHeightChanged: Nav.pageSize = Math.max(1, Math.floor(height / win.rowH) - 1)
        onMovementEnded: Nav.selectGame(currentIndex)
        delegate: Line {
            required property int index
            required property string name
            text: name
            required favorite
            current: index === Nav.gameIndex
            TapHandler { onTapped: index === Nav.gameIndex ? Nav.launchGame(index) : Nav.selectGame(index) }
        }
    }
    ArtImage {
        id: hero
        visible: win.games
        anchors.right: parent.right
        anchors.rightMargin: win.margin
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width * 0.27
        height: parent.height * 0.5
        source: win.games ? Nav.game.cover || "" : ""
    }
    YText {
        visible: win.art
        anchors.top: hero.bottom
        anchors.topMargin: Units.px(1)
        anchors.right: hero.right
        width: hero.width
        horizontalAlignment: Text.AlignHCenter
        text: [Nav.game.year, Nav.game.developer].filter(s => s).join("  ·  ")
        size: 2.8
        muted: true
    }
    HintBar {
        anchors.left: parent.left
        anchors.leftMargin: win.margin
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Units.px(1.5)
        hints: win.games ? [{ key: "accept", text: "Launch" }, { key: "back", text: "Back" }, { key: "menu", text: "Menu" }]
                         : [{ key: "accept", text: "Open" }, { key: "menu", text: "Menu" }]
    }
    StateOverlay {}
    MenuOverlay {}
    Toast {}
    LaunchOverlay {}
}

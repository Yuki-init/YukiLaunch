import QtQuick

// The bottom screen's carousel in the two-screen style: one row of tiles, the selected one centred and full size, its neighbours
// smaller and dimmer. Systems are square tiles, games box-art tiles. Pad: left/right step (up/down jump a letter
// in games, see Nav). Touch: swipe to scroll (the centred tile is selected), tap a tile to select it, tap the
// selected one to open or launch it, drag along the scrubber below to jump through a long list.
Item {
    id: root
    property bool games: false
    readonly property var model: games ? Nav.games : Nav.systems
    readonly property int navIndex: games ? Nav.gameIndex : Nav.systemIndex
    readonly property int count: view.count

    // tile size: as large as the height allows, with room for two neighbours on each side of a 4:3 screen
    readonly property real tileH: Math.max(0, Math.min(height - scrubber.height - label.height - Units.px(4), width * (games ? 0.42 : 0.34) / (games ? 0.75 : 1)))
    readonly property real tileW: games ? tileH * 0.75 : tileH
    readonly property real step: tileW * 0.86   // tile pitch: neighbours shrink to 0.78, leaving a gap
    readonly property real sideScale: 0.78

    function select(i) { games ? Nav.selectGame(i) : Nav.selectSystem(i) }
    function activate(i) { games ? Nav.launchGame(i) : Nav.openSystem(i) }
    function sync() {
        if (view.currentIndex !== navIndex)
            view.currentIndex = navIndex
    }
    onNavIndexChanged: sync()

    ListView {
        id: view
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: root.tileH + Units.px(2)
        orientation: ListView.Horizontal
        model: root.model
        cacheBuffer: root.step * 2
        highlightRangeMode: ListView.StrictlyEnforceRange
        preferredHighlightBegin: width / 2 - root.step / 2
        preferredHighlightEnd: width / 2 + root.step / 2
        highlightMoveDuration: 160
        highlightMoveVelocity: -1
        boundsBehavior: Flickable.StopAtBounds
        flickDeceleration: 2500
        Component.onCompleted: { currentIndex = root.navIndex; positionViewAtIndex(currentIndex, ListView.Center) }
        onCountChanged: root.sync() // a new system's games: the model resets, Nav keeps its index
        // a swipe moves currentIndex (the range is enforced): that is the selection
        onCurrentIndexChanged: if ((moving || dragging) && currentIndex !== root.navIndex) root.select(currentIndex)

        delegate: Item {
            id: cell
            required property int index
            required property var model
            readonly property bool current: index === root.navIndex
            // 0 at the centre, 1 one tile away
            readonly property real dist: Math.min(1.5, Math.abs(x + width / 2 - view.contentX - view.width / 2) / root.step)
            width: root.step
            height: view.height
            z: current ? 2 : 1

            Item {
                id: tile
                width: root.tileW
                height: root.tileH
                anchors.centerIn: parent
                scale: 1 - (1 - root.sideScale) * Math.min(1, cell.dist)
                opacity: 1 - 0.45 * Math.min(1, cell.dist) - 0.4 * Math.max(0, cell.dist - 1)

                SystemCard {
                    visible: !root.games
                    anchors.fill: parent
                    name: root.games ? "" : cell.model.name
                    fullName: root.games ? "" : cell.model.fullName
                    count: root.games ? 0 : cell.model.count
                    logo: root.games ? "" : cell.model.logo
                    kind: root.games ? "system" : cell.model.kind
                    current: cell.current
                    textSize: 4.2
                }
                Loader {
                    active: root.games
                    anchors.fill: parent
                    sourceComponent: Item {
                        Rectangle { // tile body: shows around art that is not 3:4
                            anchors.fill: parent
                            radius: Units.px(Theme.radius * 1.5)
                            color: Theme.surface
                        }
                        ArtImage {
                            anchors.fill: parent
                            anchors.margins: Units.px(0.6)
                            source: cell.model.cover
                            placeholder: cell.model.name
                            radius: Units.px(Theme.radius)
                        }
                        Icon {
                            visible: cell.model.favorite
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: Units.px(1.2)
                            name: "star"
                            color: Theme.favorite
                            size: 4
                        }
                    }
                }
                Rectangle { // selection ring
                    anchors.fill: parent
                    anchors.margins: -Units.px(0.9)
                    radius: Units.px(Theme.radius * 1.5) + Units.px(0.9)
                    color: "transparent"
                    border.color: Theme.accent
                    border.width: Units.px(0.6)
                    visible: cell.current && root.games
                }
            }
            TapHandler {
                onTapped: cell.current ? root.activate(cell.index) : root.select(cell.index)
            }
        }
    }

    YText {
        id: label
        anchors.top: view.bottom
        anchors.topMargin: Units.px(1)
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width * 0.9
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        text: root.games ? (Nav.game.name || "") : (Nav.system.logo ? (Nav.system.fullName || "") : "")
        size: 4
        font.bold: true
    }

    // scrubber: where the selection is in the list; press or drag along it to jump
    Item {
        id: scrubber
        anchors.top: label.bottom
        anchors.topMargin: Units.px(1)
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width * 0.8
        height: Units.px(7)
        visible: root.count > 1
        readonly property real frac: root.count > 1 ? root.navIndex / (root.count - 1) : 0
        Rectangle {
            id: track
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            height: Units.px(1)
            radius: height / 2
            color: Theme.surface2
        }
        Rectangle {
            id: thumb
            anchors.verticalCenter: parent.verticalCenter
            x: scrubber.frac * (scrubber.width - width)
            width: Math.max(Units.px(6), scrubber.width / Math.max(1, root.count))
            height: Units.px(drag.pressed ? 2.6 : 1.8)
            radius: height / 2
            color: Theme.accent
        }
        Rectangle { // the letter under the thumb, while dragging through games
            visible: drag.pressed && root.games
            anchors.bottom: thumb.top
            anchors.bottomMargin: Units.px(1.5)
            x: Math.max(0, Math.min(scrubber.width - width, thumb.x + thumb.width / 2 - width / 2))
            width: Units.px(9)
            height: width
            radius: Units.px(Theme.radius)
            color: Theme.surface2
            border.color: Theme.accent
            border.width: Units.px(0.4)
            YText {
                anchors.centerIn: parent
                text: root.games && root.count ? (Nav.games.revision, Nav.games.get(root.navIndex).letter || "") : ""
                size: 5
                font.bold: true
            }
        }
        MouseArea {
            id: drag
            anchors.fill: parent
            anchors.margins: -Units.px(2)
            preventStealing: true
            function jump(px) {
                const i = Math.round(Math.max(0, Math.min(1, px / scrubber.width)) * (root.count - 1))
                if (i !== root.navIndex)
                    root.select(i)
            }
            onPressed: (e) => jump(e.x - Units.px(2))
            onPositionChanged: (e) => jump(e.x - Units.px(2))
        }
    }
}

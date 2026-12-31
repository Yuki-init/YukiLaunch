import QtQuick

// The games on the touch screen of two: one row of box art, the selected one centred with its name under it. Pad: left and
// right step, up and down jump by letter (see Nav). Touch: swipe to scroll (the centred one is selected), tap a tile to
// select it, tap the selected one to launch it, drag along the scrubber below to jump through a long list.
Item {
    id: root
    readonly property int navIndex: Nav.gameIndex
    readonly property int count: view.count

    // as large as the height allows, with room for a neighbour on each side of a 4:3 screen
    readonly property real tileH: Math.max(0, Math.min(height - scrubber.height - label.height - Units.px(6), width * 0.52))
    readonly property real tileW: tileH * 0.75
    readonly property real step: tileW + Units.px(2.4)

    function sync() {
        if (view.currentIndex !== navIndex)
            view.currentIndex = navIndex
    }
    onNavIndexChanged: sync()
    function place() { // without the way there
        view.currentIndex = navIndex
        view.positionViewAtIndex(navIndex, ListView.Center)
        view.currentIndex = navIndex // the enforced range may have moved it meanwhile
    }
    onStepChanged: Qt.callLater(place) // the tiles get their size only once the page has its own

    ListView {
        id: view
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: root.tileH + Units.px(4)
        orientation: ListView.Horizontal
        model: Nav.games
        cacheBuffer: root.step * 2
        highlightRangeMode: ListView.StrictlyEnforceRange
        preferredHighlightBegin: width / 2 - root.step / 2
        preferredHighlightEnd: width / 2 + root.step / 2
        highlightMoveDuration: 160
        highlightMoveVelocity: -1
        boundsBehavior: Flickable.StopAtBounds
        flickDeceleration: 2500
        Component.onCompleted: Qt.callLater(root.place)
        onCountChanged: root.sync() // a new system's games: the model resets, Nav keeps its index
        // a swipe moves currentIndex (the range is enforced): that is the selection
        onCurrentIndexChanged: if ((moving || dragging) && currentIndex !== root.navIndex) Nav.selectGame(currentIndex)

        delegate: Item {
            id: cell
            required property int index
            required property string name
            required property url cover
            required property bool favorite
            readonly property bool current: index === root.navIndex
            width: root.step
            height: view.height
            z: current ? 2 : 1

            Item {
                id: tile
                width: root.tileW
                height: root.tileH
                anchors.centerIn: parent
                Rectangle { // tile body: shows around art that is not 3:4
                    anchors.fill: parent
                    radius: Units.px(Theme.radius)
                    color: Theme.surface
                }
                ArtImage {
                    anchors.fill: parent
                    anchors.margins: Units.px(0.4)
                    source: cell.cover
                    placeholder: cell.name
                    radius: Units.px(Theme.radius)
                }
                Icon {
                    visible: cell.favorite
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: Units.px(1.2)
                    name: "star"
                    color: Theme.favorite
                    size: 4
                }
                Rectangle { // selection ring
                    anchors.fill: parent
                    anchors.margins: -Units.px(1.3)
                    radius: Units.px(Theme.radius)
                    color: "transparent"
                    border.color: Theme.accent
                    border.width: Units.px(0.8)
                    visible: cell.current
                }
            }
            TapHandler {
                onTapped: cell.current ? Nav.launchGame(cell.index) : Nav.selectGame(cell.index)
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
        text: Nav.game.name || ""
        size: 4.4
        color: Theme.accent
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
            visible: drag.pressed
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
                text: root.count ? (Nav.games.revision, Nav.games.get(root.navIndex).letter || "") : ""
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
                    Nav.selectGame(i)
            }
            onPressed: (e) => jump(e.x - Units.px(2))
            onPositionChanged: (e) => jump(e.x - Units.px(2))
        }
    }
}

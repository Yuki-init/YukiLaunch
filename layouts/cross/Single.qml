import QtQuick
import Yuki

// Cross: sections across (the settings, music, videos and photos if there are any, then every system), the selected one's rows up and down through it. Systems
// and games are in view together, so there is no page to open or go back from. Nav.cross has the navigation.
// Nothing moves unless the selection does, so an idle screen costs no power.
Window {
    id: win
    color: Theme.bg
    Component.onCompleted: { Nav.systemColumns = 1; Nav.gameColumns = 1; Nav.gameHorizontal = false; Nav.cross = true }

    readonly property bool wide: Units.aspect >= 1.2
    readonly property real tile: Units.px(13)                      // a section's icon
    readonly property real step: Units.px(20)                      // from one section to the next
    readonly property real crossX: Math.round(width * (wide ? 0.2 : 0.18)) // the selected section's centre
    readonly property real barY: Math.round(height * 0.2)          // the sections' top
    readonly property real barH: tile + Units.px(6)                // with the name under it
    readonly property real rowH: Units.px(9.5)
    readonly property bool onSettings: Nav.section === 0
    readonly property bool onGames: !onSettings && !Nav.onMedia

    Background { anchors.fill: parent }
    Item { // the selected game's picture, faint, over the whole screen
        anchors.fill: parent
        opacity: win.onGames && Theme.backdrop ? 0.2 : 0
        Behavior on opacity { NumberAnimation { duration: 200 } }
        ArtImage {
            anchors.fill: parent
            source: Extras.picture.toString() ? "" : Nav.game.shot || ""
            fillMode: Image.PreserveAspectCrop
            decodeScale: 0.5
        }
    }
    GamePicture { anchors.fill: parent; shown: win.onGames; strength: 0.55 }
    Repeater { // two waves, drawn once as vectors; they shift a little with the section
        model: 2
        Image {
            required property int index
            readonly property string c: Theme.accent.toString()
            width: win.width * 1.5
            height: win.height * 0.42
            y: win.height * (index ? 0.4 : 0.34)
            x: -win.width * 0.02 * (Nav.section % 12) * (index ? 1 : 1.7)
            opacity: index ? 0.10 : 0.07
            sourceSize: Qt.size(Math.ceil(width * Units.dpr / 2), Math.ceil(height * Units.dpr / 2))
            source: "data:image/svg+xml;utf8," + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 300 80" preserveAspectRatio="none"><path fill="'
                    + c + '" d="' + (index ? "M0 48 C50 20 90 20 150 44 S250 70 300 36 L300 50 C250 82 200 74 150 60 S50 40 0 62 Z"
                                           : "M0 30 C60 60 100 62 160 36 S260 12 300 40 L300 46 C260 26 210 34 160 52 S60 76 0 42 Z") + '"/></svg>')
            Behavior on x { NumberAnimation { duration: 500; easing.type: Easing.OutCubic } }
        }
    }

    // --- one row of a section: a small picture, a title, and a line under it when selected
    component CrossRow: Item {
        id: row
        property bool current: false
        property string title
        property string note
        property url picture: ""
        property string icon: "gamepad"
        property bool favorite: false
        signal tapped()
        height: win.rowH
        opacity: current ? 1 : 0.62
        Behavior on opacity { NumberAnimation { duration: 120 } }
        Item {
            id: pic
            x: win.crossX - width / 2
            anchors.verticalCenter: parent.verticalCenter
            width: Units.px(row.current ? 9 : 6.5)
            height: width
            Behavior on width { NumberAnimation { duration: 120 } }
            ArtImage {
                id: art
                anchors.fill: parent
                source: row.picture
                visible: ready
            }
            Icon {
                anchors.centerIn: parent
                visible: !art.ready
                name: row.icon
                size: row.current ? 6 : 4.4
                color: row.current ? Theme.accent : Theme.dim
            }
        }
        Column {
            x: win.crossX + Units.px(8)
            width: row.width - x - Units.px(3)
            anchors.verticalCenter: parent.verticalCenter
            YText {
                width: parent.width
                text: row.title
                size: row.current ? 4.6 : 3.7
                font.bold: row.current
            }
            YText {
                width: parent.width
                visible: row.current && text !== ""
                text: row.note
                size: 2.9
                muted: true
            }
        }
        Icon {
            visible: row.favorite
            x: win.crossX + Units.px(5)
            anchors.verticalCenter: parent.verticalCenter
            name: "star"
            color: Theme.favorite
            size: 2.4
        }
        TapHandler { onTapped: row.tapped() }
    }

    // --- the rows. The selected one is always just under the sections; the ones before it pass above them.
    component CrossColumn: ListView {
        id: col
        anchors.fill: parent
        anchors.bottomMargin: Units.px(9)
        clip: true
        readonly property real selY: win.barY + win.barH
        boundsBehavior: Flickable.StopAtBounds
        highlightRangeMode: ListView.StrictlyEnforceRange
        preferredHighlightBegin: selY
        preferredHighlightEnd: selY + win.rowH
        highlightMoveDuration: 130
        highlightMoveVelocity: -1
        cacheBuffer: win.barH + win.rowH // the rows above are drawn a bar higher than the list has them
        Component.onCompleted: positionViewAtIndex(currentIndex, ListView.SnapPosition)
    }
    // where the art is: a list row's width stops before it
    readonly property real listW: wide && (Nav.game.hero || Nav.game.desc) ? width * 0.66 : width

    CrossColumn {
        id: games
        model: Nav.games
        currentIndex: Nav.gameIndex
        visible: opacity > 0
        opacity: win.onGames ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 120 } }
        onHeightChanged: Nav.pageSize = Math.max(1, Math.floor((height - selY) / win.rowH))
        onMovementEnded: Nav.selectGame(currentIndex)
        delegate: CrossRow {
            id: g
            required property int index
            required property string name
            required property bool favorite
            required property string systemName
            required property var model
            readonly property bool above: index < Nav.gameIndex
            width: win.listW
            transform: Translate { y: g.above ? -win.barH : 0; Behavior on y { NumberAnimation { duration: 130 } } }
            current: index === Nav.gameIndex
            title: name
            note: current ? [Nav.game.year, Nav.game.developer, Nav.game.playTime ? "Played " + Nav.game.playTime : "", Nav.system.kind !== "system" ? systemName : ""].filter(s => s).join("  ·  ") : ""
            picture: model.cover || ""
            onTapped: current ? Nav.launchGame(index) : Nav.selectGame(index)
        }
    }
    CrossColumn {
        model: Nav.settingsPages
        currentIndex: Nav.settingsRow
        visible: opacity > 0
        opacity: win.onSettings ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 120 } }
        delegate: CrossRow {
            id: s
            required property int index
            required property var modelData
            width: win.width
            transform: Translate { y: s.index < Nav.settingsRow ? -win.barH : 0; Behavior on y { NumberAnimation { duration: 130 } } }
            current: index === Nav.settingsRow
            title: modelData.label
            note: modelData.desc
            icon: "menu"
            onTapped: Nav.activateSettingsRow(index)
        }
    }

    CrossColumn {
        id: media
        model: Media.rows
        currentIndex: Media.index
        visible: opacity > 0
        opacity: Nav.onMedia ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 120 } }
        Binding { target: Media; property: "columns"; value: 1; when: Nav.onMedia }
        delegate: CrossRow {
            id: m
            required property int index
            required property var modelData
            readonly property bool playing: Player.music && Player.file === modelData.path
            width: win.width
            transform: Translate { y: m.index < Media.index ? -win.barH : 0; Behavior on y { NumberAnimation { duration: 130 } } }
            current: index === Media.index
            title: modelData.name
            note: playing ? (Player.paused ? "Paused" : "Playing") + (Player.artist ? "  ·  " + Player.artist : "") : ""
            picture: modelData.picture
            icon: playing ? (Player.paused ? "pause" : "play") : modelData.icon
            onTapped: current ? Media.activate(index) : Media.select(index)
        }
    }
    NowPlaying {
        visible: Nav.onMedia && Player.music
        anchors.right: parent.right
        anchors.rightMargin: Units.px(4)
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Units.px(10)
        width: Math.min(parent.width - Units.px(8), Units.px(90))
    }

    // --- the sections
    Item {
        id: bar
        x: win.crossX - win.tile / 2 - Nav.section * win.step
        y: win.barY
        height: win.barH
        Behavior on x { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
        Repeater {
            model: Nav.firstSystem + Library.systemCount
            delegate: Item {
                id: sec
                required property int index
                readonly property var kindOf: index > 0 && index < Nav.firstSystem ? Media.kinds[index - 1] || null : null
                readonly property var sys: index >= Nav.firstSystem ? (Nav.systems.revision, Library.systemCount, Nav.systems.get(index - Nav.firstSystem)) : ({})
                readonly property bool current: index === Nav.section
                readonly property bool near: Math.abs(index - Nav.section) < 8 // the rest are off the screen
                x: index * win.step
                width: win.tile
                height: win.tile
                visible: near
                opacity: current ? 1 : 0.55
                Behavior on opacity { NumberAnimation { duration: 150 } }
                Rectangle {
                    anchors.fill: parent
                    scale: sec.current ? 1 : 0.76
                    Behavior on scale { NumberAnimation { duration: 150 } }
                    radius: Units.px(Theme.radius * 1.5)
                    color: sec.current ? Theme.surface2 : Theme.surface
                    border.color: sec.current ? Theme.accent : "transparent"
                    border.width: Units.px(0.4)
                    ArtImage {
                        id: logo
                        anchors.fill: parent
                        anchors.margins: Units.px(1.5)
                        visible: ready
                        source: sec.near && sec.sys.logo ? sec.sys.logo : ""
                    }
                    Icon { // no logo: what kind of machine it is, over its short name
                        id: kind
                        readonly property bool named: sec.sys.kind === "system"
                        visible: !logo.ready
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: named ? Units.px(1.6) : (parent.height - height) / 2
                        name: sec.index === 0 ? "menu" : sec.kindOf ? sec.kindOf.icon : sec.sys.icon || "gamepad"
                        color: sec.sys.kind === "favorites" ? Theme.favorite : Theme.accent
                        size: 6.4
                    }
                    Text {
                        anchors.top: kind.bottom
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: Units.px(0.8)
                        x: Units.px(0.8)
                        width: parent.width - 2 * x
                        visible: kind.visible && kind.named
                        text: (sec.sys.name || "").toUpperCase()
                        color: Theme.text
                        font.family: Theme.font
                        font.bold: true
                        font.pixelSize: Math.round(Units.u * 2.8)
                        minimumPixelSize: Math.round(Units.u * 2)
                        fontSizeMode: Text.HorizontalFit
                        elide: Text.ElideRight
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
                TapHandler { onTapped: Nav.selectSection(sec.index) }
            }
        }
    }
    YText { // the selected section's name
        x: Math.max(Units.px(3), win.crossX - width / 2)
        y: win.barY + win.tile + Units.px(0.8)
        width: Math.min(implicitWidth, win.width * 0.6)
        text: win.onSettings ? "Settings" : Nav.onMedia ? Media.title + (Media.rows.length ? "  " + (Media.index + 1) + "/" + Media.rows.length : "") : (Nav.system.fullName || "") + "  " + (Nav.gameIndex + 1) + "/" + Nav.gameCount
        size: 3
        font.bold: true
        color: Theme.accent
    }

    // --- the selected game's art, on the right (below on square screens there is no room for it)
    Item {
        visible: win.wide && win.onGames
        anchors.right: parent.right
        anchors.rightMargin: Units.px(4)
        y: games.selY
        width: win.width * 0.3
        height: win.height - y - Units.px(13)
        ArtImage {
            id: hero
            width: parent.width
            height: Math.min(parent.height * 0.62, width * 0.8)
            source: Nav.game.hero || ""
            verticalAlignment: Image.AlignTop
        }
        YText {
            y: hero.ready ? hero.height + Units.px(2) : 0
            width: parent.width
            height: parent.height - y
            text: Nav.game.desc || ""
            size: 2.9
            muted: true
            wrapMode: Text.WordWrap
        }
    }

    StatusBar {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: Units.px(4)
    }
    HintBar {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: Units.px(2)
        hints: win.onSettings
            ? [{ key: "accept", text: "Open" }, { key: "back", text: "Games" }, { key: "menu", text: "Menu" }]
            : Nav.onMedia ? [{ key: "accept", text: Media.kind === "photo" ? "Open" : "Play" }].concat(Player.music
                ? [{ key: "favorite", text: Player.paused ? "Resume" : "Pause" }, { key: "nextSystem", text: "Track" }] : [])
                .concat([{ key: "back", text: "Back" }, { key: "menu", text: "Menu" }])
            : [{ key: "accept", text: "Launch" }, { key: "favorite", text: Nav.game.favorite ? "Unfavorite" : "Favorite" },
               { key: "nextSystem", text: "Letter" }, { key: "menu", text: "Menu" }]
    }
    StateOverlay {}
    MenuOverlay {}
    Toast {}
    LaunchOverlay {}
}

import QtQuick
import Yuki

// Cross: sections across (the settings, music, videos and photos if there are any, then every system), the selected one's rows up and down through it. Systems
// and games are in view together, so there is no page to open or go back from. Nav.cross has the navigation.
// The icons stand bare on a ribbon of light, in a colour for each month where the colours are the layout's own.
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
    Rectangle { // the month's colour
        id: month
        // hue, saturation and lightness, January to December
        readonly property var months: [[0.60, 0.12, 0.46], [0.13, 0.62, 0.36], [0.24, 0.50, 0.35], [0.93, 0.42, 0.47], [0.37, 0.55, 0.31], [0.74, 0.38, 0.46],
                                       [0.50, 0.62, 0.34], [0.60, 0.68, 0.40], [0.79, 0.45, 0.35], [0.09, 0.70, 0.38], [0.06, 0.48, 0.29], [0.99, 0.62, 0.36]]
        readonly property var c: months[new Date().getMonth()]
        anchors.fill: parent
        visible: Config.themeName === "cross"
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.hsla(month.c[0], month.c[1], month.c[2] * 0.62, 1) }
            GradientStop { position: 0.55; color: Qt.hsla(month.c[0], month.c[1], month.c[2], 1) }
            GradientStop { position: 1; color: Qt.hsla(month.c[0], month.c[1], month.c[2] * 0.42, 1) }
        }
    }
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
    Image { // the ribbon: sheets of light with a bright edge, drawn once as vectors; it shifts a little with the section
        width: win.width * 1.4
        height: win.height * 0.62
        y: win.height * 0.34
        x: -win.width * 0.03 * (Nav.section % 12)
        opacity: 0.8
        sourceSize: Qt.size(Math.ceil(width * Units.dpr / 2), Math.ceil(height * Units.dpr / 2))
        Behavior on x { NumberAnimation { duration: 700; easing.type: Easing.OutCubic } }
        source: {
            const c = Theme.accent.toString()
            const sheets = [["M0 60 C70 20 130 34 200 62 S330 92 400 40", "L400 130 C330 150 260 116 200 104 S70 84 0 128 Z", 0.20, 0.5],
                            ["M0 78 C80 44 150 40 220 66 S340 84 400 56", "L400 110 C340 128 270 120 200 92 S70 74 0 104 Z", 0.16, 0.32],
                            ["M0 92 C60 100 140 92 210 60 S340 30 400 72", "L400 96 C340 60 270 74 210 92 S60 124 0 110 Z", 0.14, 0.4]]
            let out = ""
            sheets.forEach((w, i) => out += '<linearGradient id="g' + i + '" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="' + c + '" stop-opacity="' + w[2]
                + '"/><stop offset="1" stop-color="' + c + '" stop-opacity="0"/></linearGradient><path d="' + w[0] + ' ' + w[1] + '" fill="url(#g' + i + ')"/><path d="' + w[0]
                + '" fill="none" stroke="' + c + '" stroke-opacity="' + w[3] + '" stroke-width="0.7"/>')
            return "data:image/svg+xml;utf8," + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 400 160" preserveAspectRatio="none">' + out + '</svg>')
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
            width: Units.px(row.current ? 9.4 : 7)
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
                size: row.current ? 8 : 5
                color: Theme.text
            }
        }
        Column {
            x: win.crossX + Units.px(9)
            width: row.width - x - Units.px(3)
            anchors.verticalCenter: parent.verticalCenter
            YText {
                width: parent.width
                text: row.title
                size: row.current ? 4.7 : 3.9
            }
            YText {
                width: parent.width
                visible: row.current && text !== ""
                text: row.note
                size: 3
                muted: true
            }
        }
        Icon {
            visible: row.favorite
            x: win.crossX + Units.px(5.6)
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
                opacity: current ? 1 : 0.6
                Behavior on opacity { NumberAnimation { duration: 150 } }
                ArtImage {
                    id: logo
                    anchors.fill: kind
                    anchors.margins: -Units.px(sec.current ? 1 : 0.6)
                    visible: ready
                    source: sec.near && sec.sys.logo ? sec.sys.logo : ""
                }
                Icon {
                    id: kind
                    opacity: logo.ready ? 0 : 1
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: Units.px(sec.current ? 1 : 3.4)
                    name: sec.index === 0 ? "menu" : sec.kindOf ? sec.kindOf.icon : sec.sys.icon || "gamepad"
                    size: sec.current ? 10.5 : 7
                }
                YText { // its short name, as several look alike; the selected one has its full name under it
                    visible: !sec.current && sec.sys.kind === "system"
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    width: Math.min(implicitWidth, win.step - Units.px(1))
                    text: (sec.sys.name || "").toUpperCase()
                    size: 2.4
                }
                TapHandler { onTapped: Nav.selectSection(sec.index) }
            }
        }
    }
    YText { // the selected section's name
        x: Math.max(Units.px(3), win.crossX - width / 2)
        y: win.barY + win.tile + Units.px(0.8)
        width: Math.min(implicitWidth, win.width * 0.75)
        text: win.onSettings ? "Settings" : Nav.onMedia ? Media.title + (Media.rows.length ? "  " + (Media.index + 1) + "/" + Media.rows.length : "") : (Nav.system.fullName || "") 
        size: 3.2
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

    Rectangle { // the date, time and battery, in a strip that runs off the right edge
        x: win.width - width + radius
        y: Units.px(4)
        width: status.width + Units.px(6) + radius
        height: Units.px(6.6)
        radius: Units.px(1.6)
        color: Qt.alpha("#000000", 0.18)
        border.color: Qt.alpha(Theme.text, 0.4)
        border.width: Math.max(1, Units.px(0.2))
        Row {
            id: status
            x: Units.px(3)
            anchors.verticalCenter: parent.verticalCenter
            spacing: Units.px(2)
            Icon { visible: Player.music; anchors.verticalCenter: parent.verticalCenter; name: Player.paused ? "pause" : "music"; size: 3.2 }
            YText { anchors.verticalCenter: parent.verticalCenter; text: Device.date.split(" ")[0] + "  " + Device.time; size: 3.2 }
            Battery { visible: Device.battery >= 0; anchors.verticalCenter: parent.verticalCenter }
        }
    }
    YText {
        anchors.right: parent.right
        anchors.rightMargin: Units.px(4)
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Units.px(4)
        visible: win.wide && win.onGames && Nav.gameCount > 0
        text: (Nav.gameIndex + 1) + " / " + Nav.gameCount
        size: 3
        muted: true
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

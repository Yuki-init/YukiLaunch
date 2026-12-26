import QtQuick

// First load, and the empty library: where to put games.
Rectangle {
    anchors.fill: parent
    color: Theme.bg
    readonly property bool empty: !Library.loading && Library.systemCount === 0
    visible: Library.systemCount === 0
    property bool detail: true

    Column {
        anchors.centerIn: parent
        width: parent.width * 0.86
        spacing: Units.px(2)
        Icon {
            anchors.horizontalCenter: parent.horizontalCenter
            name: "yuki"
            color: Theme.accent
            size: 14
        }
        YText {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: parent.parent.empty ? "No games found" : "Loading games…"
            size: 5.2
            font.bold: true
        }
        YText {
            width: parent.width
            visible: parent.parent.empty && parent.parent.detail
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: "Put games in " + Library.romDirectory + ", one folder per system, as ES-DE names them (for example "
                  + Library.romDirectory + "/snes)."
            size: 3.4
            muted: true
        }
    }
    HintBar {
        visible: parent.empty
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: Units.px(3)
        hints: [{ key: "menu", text: "Menu" }]
    }
}

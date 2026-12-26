import QtQuick

// textlist: games in the gamelist view, systems in the system view.
EsItem {
    id: tl
    readonly property bool games: viewName === "gamelist"
    readonly property real fontPx: Math.max(6, v("fontSize", 0.045) * vs)
    readonly property real rowH: fontPx * v("lineSpacing", 1.5)
    readonly property real margin: v("horizontalMargin", 0) * vw
    readonly property int align: v("horizontalAlignment", "left") === "center" ? Text.AlignHCenter
                               : v("horizontalAlignment", "left") === "right" ? Text.AlignRight : Text.AlignLeft
    Component.onCompleted: if (games) Nav.gameHorizontal = false

    FontLoader { id: fl; source: tl.v("fontPath", "") }

    ListView {
        id: list
        anchors.fill: parent
        clip: true
        model: tl.games ? Nav.games : Nav.systems
        currentIndex: tl.games ? Nav.gameIndex : Nav.systemIndex
        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: height / 2 - tl.rowH / 2
        preferredHighlightEnd: height / 2 + tl.rowH / 2
        highlightMoveDuration: 90
        highlightMoveVelocity: -1
        boundsBehavior: Flickable.StopAtBounds
        onHeightChanged: if (tl.games) Nav.pageSize = Math.max(1, Math.floor(height / tl.rowH) - 1)
        highlight: Item {
            Rectangle {
                x: tl.v("selectorHorizontalOffset", 0) * tl.vw
                width: tl.p.selectorWidth !== undefined ? tl.p.selectorWidth * tl.vw : list.width
                height: tl.p.selectorHeight !== undefined ? tl.p.selectorHeight * tl.vh : tl.rowH
                anchors.verticalCenter: parent.verticalCenter
                color: tl.v("selectorColor", "#333333")
            }
        }
        delegate: Item {
            id: row
            required property int index
            required property var model
            width: ListView.view.width
            height: tl.rowH
            readonly property bool current: ListView.isCurrentItem
            Text {
                anchors.fill: parent
                anchors.leftMargin: tl.margin
                anchors.rightMargin: tl.margin
                verticalAlignment: Text.AlignVCenter
                horizontalAlignment: tl.align
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: (tl.games && row.model.favorite && tl.v("indicators", "symbols") !== "none" ? "★ " : "")
                      + EsData.letterCase(tl.games ? row.model.name : row.model.fullName, tl.v("letterCase", "none"))
                color: row.current ? tl.v("selectedColor", tl.v("primaryColor", "#0000ff")) : tl.v("primaryColor", "#0000ff")
                font.family: fl.status === FontLoader.Ready ? fl.font.family : Theme.font
                font.pixelSize: tl.fontPx
                renderType: tl.fontPx < 28 ? Text.NativeRendering : Text.QtRendering
            }
            TapHandler {
                onTapped: {
                    if (tl.games)
                        row.index === Nav.gameIndex ? Nav.launchGame(row.index) : Nav.selectGame(row.index)
                    else
                        row.index === Nav.systemIndex ? Nav.openSystem(row.index) : Nav.selectSystem(row.index)
                }
            }
        }
    }
}

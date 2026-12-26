import QtQuick

EsText {
    id: d
    raw: {
        if (kind === "clock") return clockText
        const which = v("metadata", "releasedate")
        const ms = which === "lastplayed" ? Nav.game.lastPlayedMs : Nav.game.releasedMs
        return EsTheme.formatDate(ms || 0, v("format", "%Y-%m-%d"), v("displayRelative", which === "lastplayed"))
    }
    property string clockText: EsTheme.formatDate(Date.now(), v("format", "%H:%M"), false)
    Timer {
        running: d.kind === "clock"
        interval: 10000
        repeat: true
        onTriggered: d.clockText = EsTheme.formatDate(Date.now(), d.v("format", "%H:%M"), false)
    }
}

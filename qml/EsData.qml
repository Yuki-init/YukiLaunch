pragma Singleton
import QtQuick

// Values ES-DE theme elements ask for (metadata, systemdata, imageType), from Nav.
QtObject {
    function letterCase(s, mode) {
        if (!s) return ""
        switch (mode) {
        case "uppercase": return s.toUpperCase()
        case "lowercase": return s.toLowerCase()
        case "capitalize": return s.replace(/(^|\s)(\S)/g, (m, a, b) => a + b.toUpperCase())
        default: return s
        }
    }
    function meta(key) {
        const g = Nav.game
        if (!g || g.name === undefined) return ""
        switch (key) {
        case "name": return g.name
        case "description": return g.desc || ""
        case "developer": return g.developer || ""
        case "publisher": return g.publisher || ""
        case "genre": return g.genre || ""
        case "players": return g.players || ""
        case "rating": return g.rating >= 0 ? String(Math.round(g.rating * 10) / 2) : ""
        case "playcount": return String(g.playCount || 0)
        case "systemName": case "sourceSystemName": return g.system || ""
        case "systemFullname": case "sourceSystemFullname": return g.systemName || ""
        case "altemulator": case "emulator": return g.altEmulator || ""
        case "physicalName": return (g.file || "").replace(/\.[^.]*$/, "")
        case "physicalNameExtension": return g.file || ""
        default: return ""
        }
    }
    function sys(key) {
        const s = Nav.system
        if (!s || s.name === undefined) return ""
        const n = s.count || 0, f = s.favorites || 0
        switch (key) {
        case "name": return s.name
        case "fullname": return s.fullName
        case "gamecount": return n + (n === 1 ? " game available" : " games available")
                                 + (f > 0 ? ", " + f + (f === 1 ? " favorite" : " favorites") : "")
        case "gamecountGames": return n + (n === 1 ? " game" : " games")
        case "gamecountGamesNoText": return String(n)
        case "gamecountFavorites": return f + (f === 1 ? " favorite" : " favorites")
        case "gamecountFavoritesNoText": return String(f)
        default: return ""
        }
    }
    // imageType "cover, screenshot" -> the first of those the game has
    readonly property var mediaTypes: ({
        image: ["miximages", "screenshots", "covers"], miximage: ["miximages"], marquee: ["marquees"],
        screenshot: ["screenshots"], titlescreen: ["titlescreens"], cover: ["covers"], backcover: ["backcovers"],
        "3dbox": ["3dboxes"], physicalmedia: ["physicalmedia"], fanart: ["fanart"]
    })
    function media(map, imageType) {
        if (!map || !imageType) return ""
        for (const t of String(imageType).split(",")) {
            for (const folder of (mediaTypes[t.trim()] || [])) {
                if (map[folder]) return map[folder]
            }
        }
        return ""
    }
}

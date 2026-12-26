import QtQuick

// One view of an ES-DE theme, drawn from its elements in zIndex order.
Item {
    id: root
    property string view: "system"
    clip: true

    Repeater {
        model: EsElementModel {
            view: root.view
            system: Nav.system.name || ""
            aspect: root.height > 0 ? root.width / root.height : 4 / 3
        }
        delegate: Loader {
            required property string type
            required property string name
            required property var props
            readonly property real vw: root.width
            readonly property real vh: root.height
            readonly property string viewName: root.view
            sourceComponent: {
                switch (type) {
                case "image": case "video": return imageC
                case "text": case "gamelistinfo": return textC
                case "datetime": case "clock": return dateC
                case "rating": return ratingC
                case "textlist": return textlistC
                case "carousel": return carouselC
                case "helpsystem": return helpC
                case "systemstatus": return statusC
                case "badges": return badgesC
                default: return null
                }
            }
        }
    }
    Component { id: imageC; EsImage {} }
    Component { id: textC; EsText {} }
    Component { id: dateC; EsDateTime {} }
    Component { id: ratingC; EsRating {} }
    Component { id: textlistC; EsTextList {} }
    Component { id: carouselC; EsCarousel {} }
    Component { id: helpC; EsHelp {} }
    Component { id: statusC; EsSystemStatus {} }
    Component { id: badgesC; EsBadges {} }
}

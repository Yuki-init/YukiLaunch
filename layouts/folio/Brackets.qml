import QtQuick
import Yuki

// Four corners in the accent colour round what is selected, breathing a little.
Item {
    id: root
    property real arm: Units.px(4)
    property real thick: Units.px(1.3)
    readonly property real edge: Units.px(0.4) // of the surface colour, to stand out on any wallpaper
    property real out: Units.px(1)
    anchors.fill: parent
    anchors.margins: -out
    Repeater {
        model: 4
        delegate: Item {
            id: corner
            required property int index
            width: root.arm
            height: root.arm
            x: index % 2 ? root.width - width : 0
            y: index > 1 ? root.height - height : 0
            rotation: [0, 90, 270, 180][index]
            Rectangle { x: -root.edge; y: x; width: parent.width + 2 * root.edge; height: root.thick + 2 * root.edge; radius: height / 2; color: Theme.surface }
            Rectangle { x: -root.edge; y: x; width: root.thick + 2 * root.edge; height: parent.height + 2 * root.edge; radius: width / 2; color: Theme.surface }
            Rectangle { width: parent.width; height: root.thick; radius: height / 2; color: Theme.accent }
            Rectangle { width: root.thick; height: parent.height; radius: width / 2; color: Theme.accent }
        }
    }
    SequentialAnimation on out {
        running: root.visible && Qt.application.state === Qt.ApplicationActive
        loops: 12 // then it rests, and the screen need not be drawn again
        NumberAnimation { to: Units.px(1.8); duration: 550; easing.type: Easing.InOutSine }
        NumberAnimation { to: Units.px(1); duration: 550; easing.type: Easing.InOutSine }
    }
}

import QtQuick

// Thin progress / usage bar
Rectangle {
    id: bar
    property real value: 0          // 0..1
    property color fill: Theme.pri
    implicitHeight: 6
    radius: height / 2
    color: Theme.track
    Rectangle {
        width: Math.max(bar.value > 0 ? bar.height : 0, parent.width * Math.max(0, Math.min(1, bar.value)))
        height: parent.height
        radius: parent.radius
        color: bar.fill
        Behavior on width { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
    }
}

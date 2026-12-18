import QtQuick

Rectangle {
    id: b
    property string text: ""
    property bool danger: false
    signal clicked()
    implicitWidth: label.implicitWidth + 28
    implicitHeight: 32
    radius: 9
    opacity: enabled ? 1 : 0.4
    readonly property color base: danger ? Theme.bad : Theme.pri
    color: area.pressed ? Qt.darker(base, 1.1) : base
    Text {
        id: label
        anchors.centerIn: parent
        text: b.text
        color: b.danger ? "#FFFFFF" : Theme.onPri
        font.family: Theme.font; font.pixelSize: 12; font.weight: Font.DemiBold
    }
    MouseArea { id: area; anchors.fill: parent; cursorShape: Qt.PointingHandCursor; enabled: b.enabled; onClicked: b.clicked() }
}

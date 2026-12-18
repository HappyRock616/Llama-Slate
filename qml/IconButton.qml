import QtQuick

// Round glyph button for the header (settings, pin, back)
Rectangle {
    id: b
    property string icon: ""
    property bool on: false
    property string tip: ""
    signal clicked()
    width: 30; height: 30; radius: 15
    color: on ? Qt.rgba(Theme.pri.r, Theme.pri.g, Theme.pri.b, 0.18) : area.containsMouse ? Theme.panel2 : "transparent"
    Text {
        anchors.centerIn: parent
        text: b.icon
        color: b.on ? Theme.acc : Theme.tx2
        font.family: Theme.icons; font.pixelSize: 14
    }
    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: b.clicked() }
}

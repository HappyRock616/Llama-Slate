import QtQuick

// Outline button; "danger" turns it red (stop), "icon" puts a Segoe MDL2 glyph before the text
Rectangle {
    id: b
    property string text: ""
    property string icon: ""
    property bool danger: false
    property color textColor: danger ? Theme.bad : Theme.tx
    signal clicked()
    implicitWidth: row.implicitWidth + 24
    implicitHeight: 32
    radius: 9
    opacity: enabled ? 1 : 0.4
    color: area.containsMouse && enabled ? Theme.panel2 : "transparent"
    border.width: 1
    border.color: danger ? Qt.rgba(Theme.bad.r, Theme.bad.g, Theme.bad.b, 0.5) : Theme.line
    Row {
        id: row
        anchors.centerIn: parent
        spacing: 7
        Text {
            visible: b.icon !== ""
            anchors.verticalCenter: parent.verticalCenter
            text: b.icon
            color: b.textColor
            font.family: Theme.icons; font.pixelSize: 12
        }
        Text {
            visible: b.text !== ""
            anchors.verticalCenter: parent.verticalCenter
            text: b.text
            color: b.textColor
            font.family: Theme.font; font.pixelSize: 12; font.weight: Font.DemiBold
        }
    }
    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; enabled: b.enabled; onClicked: b.clicked() }
}

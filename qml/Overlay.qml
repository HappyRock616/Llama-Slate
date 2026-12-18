import QtQuick
import QtQuick.Layouts

// In-window dialog (no separate pop-up windows): dims the panel and shows a card in the middle
Rectangle {
    id: ov
    property alias content: holder.data
    property string title: ""
    signal dismissed()
    anchors.fill: parent
    color: Qt.rgba(0, 0, 0, 0.55)
    visible: false
    z: 50
    MouseArea { anchors.fill: parent; onClicked: ov.dismissed() }
    Card {
        anchors.centerIn: parent
        width: Math.min(parent.width - 32, 400)
        height: inner.implicitHeight + 32
        color: Theme.panel
        MouseArea { anchors.fill: parent }          // clicks inside the card don't close it
        ColumnLayout {
            id: inner
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
            spacing: 10
            Text {
                text: ov.title
                visible: text !== ""
                color: Theme.tx
                font.family: Theme.font; font.pixelSize: 16; font.weight: Font.DemiBold
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
            }
            ColumnLayout { id: holder; Layout.fillWidth: true; spacing: 8 }
        }
    }
}

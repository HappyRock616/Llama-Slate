import QtQuick

// A small figure with a caption, e.g. "62 °C / Temp"
Column {
    id: s
    property string value: "–"
    property string unit: ""
    property string caption: ""
    property color valueColor: Theme.tx
    spacing: 1
    Row {
        spacing: 3
        Text {
            text: s.value
            color: s.valueColor
            font.family: Theme.font; font.pixelSize: 17; font.weight: Font.DemiBold
        }
        Text {
            anchors.baseline: parent.children[0].baseline
            text: s.unit
            color: Theme.tx2
            font.family: Theme.font; font.pixelSize: 11
        }
    }
    Text {
        text: s.caption
        color: Theme.tx2
        font.family: Theme.font; font.pixelSize: 10
    }
}

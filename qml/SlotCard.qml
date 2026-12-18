import QtQuick
import QtQuick.Layouts

// One slot of the loaded model: who uses it, what it is doing, how fast, how full its context is
Card {
    id: card
    property var s: ({})
    property color accent: Theme.pri
    property string accentKind: "pri"
    readonly property string phase: s.phase || "idle"
    readonly property bool stalled: s.stalled === true
    implicitHeight: col.implicitHeight + 24

    ColumnLayout {
        id: col
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Rectangle {
                property real pulse: 1
                width: 10; height: 10; radius: 5
                color: card.stalled ? Theme.warn : card.phase === "idle" ? Theme.tx2 : card.accent
                opacity: card.phase === "idle" ? 0.5 : pulse
                SequentialAnimation on pulse {
                    running: card.phase !== "idle"
                    loops: Animation.Infinite
                    NumberAnimation { to: 0.35; duration: 600 }
                    NumberAnimation { to: 1; duration: 600 }
                }
            }
            Text {
                text: card.s.who || "Slot"
                color: Theme.tx
                font.family: Theme.font; font.pixelSize: 14; font.weight: Font.DemiBold
            }
            Text {
                text: "slot " + (card.s.id !== undefined ? card.s.id : "?")
                color: Theme.tx2
                font.family: Theme.font; font.pixelSize: 11
            }
            Item { Layout.fillWidth: true }
            Tag {
                text: card.stalled ? "no tokens for " + card.s.quiet + " s" : card.phase === "reading" ? "reading prompt"
                    : card.phase === "writing" ? "writing" : "idle"
                kind: card.stalled ? "warn" : card.phase === "idle" ? "" : card.accentKind
            }
        }

        // Live figure: writing speed, or prompt progress
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Text {
                text: card.phase === "writing" ? Theme.rate(card.s.rate) : card.phase === "reading" ? Theme.rate(card.s.promptRate) : "–"
                color: card.phase === "idle" ? Theme.tx2 : Theme.tx
                font.family: Theme.font; font.pixelSize: 26; font.weight: Font.DemiBold
            }
            Column {
                Layout.fillWidth: true
                Text {
                    text: card.phase === "reading" ? "tokens/s reading" : card.phase === "writing" ? "tokens/s writing" : "waiting for work"
                    color: Theme.tx2
                    font.family: Theme.font; font.pixelSize: 11
                }
                Text {
                    text: card.phase === "writing" ? Theme.tokens(card.s.decoded) + " tokens so far"
                        : card.phase === "reading" ? Theme.tokens(card.s.promptDone) + " of " + Theme.tokens(card.s.promptTotal) + " tokens"
                        : ""
                    visible: text !== ""
                    color: Theme.tx2
                    font.family: Theme.font; font.pixelSize: 11
                }
            }
        }
        Bar {
            Layout.fillWidth: true
            visible: card.phase === "reading"
            value: card.s.promptTotal > 0 ? card.s.promptDone / card.s.promptTotal : 0
            fill: card.accent
        }

        // Context in use
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4
            RowLayout {
                Layout.fillWidth: true
                Text { text: "Context"; color: Theme.tx2; font.family: Theme.font; font.pixelSize: 11 }
                Item { Layout.fillWidth: true }
                Text {
                    text: Theme.tokens(card.s.ctxUsed) + " / " + Theme.tokens(card.s.ctx)
                    color: Theme.tx; font.family: Theme.font; font.pixelSize: 11
                }
            }
            Bar {
                Layout.fillWidth: true
                value: card.s.ctx > 0 ? card.s.ctxUsed / card.s.ctx : 0
                fill: card.s.ctx > 0 && card.s.ctxUsed / card.s.ctx > 0.85 ? Theme.warn : Qt.rgba(card.accent.r, card.accent.g, card.accent.b, 0.7)
            }
        }

        // Last finished request, from the router log
        Text {
            Layout.fillWidth: true
            visible: (card.s.lastGenTokens || 0) > 0 || (card.s.lastPromptTokens || 0) > 0
            text: "Last: read " + Theme.tokens(card.s.lastPromptTokens) + " at " + Theme.rate(card.s.lastPromptTps) + " t/s, wrote "
                  + Theme.tokens(card.s.lastGenTokens) + " at " + Theme.rate(card.s.lastGenTps) + " t/s · " + Theme.ago(card.s.lastAgo)
            color: Theme.tx2
            wrapMode: Text.WordWrap
            font.family: Theme.font; font.pixelSize: 11
        }
    }
}

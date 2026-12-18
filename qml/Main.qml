import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import LlamaSlate

Window {
    id: win
    width: Number(Backend.setting("w", 440))
    height: Number(Backend.setting("h", 860))
    minimumWidth: 380
    minimumHeight: 480
    visible: true
    title: "Llama Slate"
    color: Theme.bg
    property bool onTop: Backend.setting("onTop", false) === true
    flags: Qt.Window | (onTop ? Qt.WindowStaysOnTopHint : 0)

    property string confirmKind: ""          // restart, restart-router, restart-embed, stop, unload
    property bool picking: false
    property bool settingsOpen: false

    readonly property var m: Backend.model
    readonly property bool hasModel: m.id !== undefined
    readonly property bool anyBusy: Backend.slotList.some(s => s.busy)
    readonly property string health: !Backend.routerUp ? "down" : !hasModel ? "idle" : m.status !== "loaded" ? "loading" : anyBusy ? "busy" : "ready"

    Component.onCompleted: {
        const sx = Backend.setting("x", null), sy = Backend.setting("y", null)
        if (sx !== null && sy !== null) {
            // Only restore a position that is still on a screen
            const ok = Qt.application.screens.some(s => sx >= s.virtualX - 50 && sx < s.virtualX + s.width - 100 &&
                                                         sy >= s.virtualY - 10 && sy < s.virtualY + s.height - 100)
            if (ok) { x = Number(sx); y = Number(sy) }
        }
    }
    Timer {
        id: saveGeo
        interval: 800
        onTriggered: {
            if (win.visibility !== Window.Windowed) return
            Backend.setSetting("x", win.x); Backend.setSetting("y", win.y)
            Backend.setSetting("w", win.width); Backend.setSetting("h", win.height)
        }
    }
    onXChanged: saveGeo.restart()
    onYChanged: saveGeo.restart()
    onWidthChanged: saveGeo.restart()
    onHeightChanged: saveGeo.restart()

    // Self-test hooks: the same state changes the buttons make
    function selfTest(cmd, arg) {
        if (cmd === "settings") settingsOpen = arg
        else if (cmd === "settingsTab") settings.tab = arg
        else if (cmd === "look") Theme.look = arg
        else if (cmd === "theme") Theme.themeName = arg
        else if (cmd === "confirm") confirmKind = arg
        else if (cmd === "scroll") scroll.contentItem.contentY = arg ? Math.max(0, scroll.contentItem.contentHeight - scroll.contentItem.height) : 0
        return true
    }

    function confirmed() {
        const k = confirmKind
        confirmKind = ""
        if (k === "restart") Backend.restartServers("all")
        else if (k === "restart-router") Backend.restartServers("router")
        else if (k === "restart-embed") Backend.restartServers("embed")
        else if (k === "stop") Backend.stopServers("all")
        else if (k === "unload") Backend.unloadModel()
    }

    ScrollView {
        id: scroll
        anchors.fill: parent
        anchors.margins: 12
        clip: true
        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        visible: !win.settingsOpen

        ColumnLayout {
            width: scroll.availableWidth
            spacing: 10

            // ---------------------------------------------------------------- header
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                Rectangle {
                    width: 12; height: 12; radius: 6
                    color: win.health === "down" ? Theme.bad : win.health === "loading" ? Theme.warn
                         : win.health === "idle" ? Theme.tx2 : Theme.good
                }
                Column {
                    Layout.fillWidth: true
                    Text {
                        text: "llama.cpp"
                        color: Theme.tx
                        font.family: Theme.font; font.pixelSize: 18; font.weight: Font.DemiBold
                    }
                    Text {
                        text: win.health === "down" ? "not running"
                            : (win.health === "idle" ? "running, no model loaded" : win.health === "loading" ? "loading a model"
                               : win.health === "busy" ? "working" : "ready") + (Backend.uptime !== "" ? " · up " + Backend.uptime : "")
                        color: Theme.tx2
                        font.family: Theme.font; font.pixelSize: 11
                    }
                }
                IconButton {
                    icon: win.onTop ? "\uE840" : "\uE718"
                    on: win.onTop
                    onClicked: { win.onTop = !win.onTop; Backend.setSetting("onTop", win.onTop) }
                }
                IconButton { icon: "\uE713"; onClicked: win.settingsOpen = true }
            }

            // ---------------------------------------------------------------- last action
            Card {
                Layout.fillWidth: true
                visible: Backend.actionText !== ""
                implicitHeight: actRow.implicitHeight + 16
                border.color: Backend.actionKind === "bad" ? Theme.bad : Backend.actionKind === "warn" ? Theme.warn
                            : Backend.actionKind === "ok" ? Theme.good : Theme.line
                RowLayout {
                    id: actRow
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 10 }
                    spacing: 8
                    BusyIndicator { visible: Backend.working; running: visible; implicitWidth: 18; implicitHeight: 18 }
                    Text {
                        Layout.fillWidth: true
                        text: Backend.actionText
                        color: Theme.tx; wrapMode: Text.WordWrap
                        font.family: Theme.font; font.pixelSize: 12
                    }
                }
            }

            // ---------------------------------------------------------------- not running
            Card {
                Layout.fillWidth: true
                visible: !Backend.routerUp
                implicitHeight: downCol.implicitHeight + 24
                ColumnLayout {
                    id: downCol
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                    spacing: 8
                    Text {
                        text: "llama.cpp is not running"
                        color: Theme.tx; font.family: Theme.font; font.pixelSize: 14; font.weight: Font.DemiBold
                    }
                    Text {
                        Layout.fillWidth: true
                        text: "Tony and Hindsight can't answer until it runs. Start brings up the router and the embedder; the model loads with the first request."
                        color: Theme.tx2; wrapMode: Text.WordWrap
                        font.family: Theme.font; font.pixelSize: 11
                    }
                    PrimaryButton { text: "Start llama.cpp"; enabled: !Backend.working; onClicked: Backend.startServers() }
                }
            }

            // ---------------------------------------------------------------- model
            Card {
                Layout.fillWidth: true
                visible: Backend.routerUp
                implicitHeight: modelCol.implicitHeight + 24
                ColumnLayout {
                    id: modelCol
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                    spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        SectionLabel { text: "Model"; Layout.fillWidth: true }
                        Tag {
                            text: !win.hasModel ? "none loaded" : win.m.status
                            kind: !win.hasModel ? "" : win.m.status === "loaded" ? "good" : "warn"
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: win.hasModel ? win.m.id : "No model loaded"
                        color: win.hasModel ? Theme.tx : Theme.tx2
                        elide: Text.ElideMiddle
                        font.family: Theme.font; font.pixelSize: 15; font.weight: Font.DemiBold
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        visible: win.hasModel
                        Tag { visible: (win.m.quant || "") !== ""; text: win.m.quant || ""; kind: "pri" }
                        Tag { visible: (win.m.slots || 0) > 0; text: (win.m.slots || 0) + " slots × " + Theme.tokens(win.m.ctxPerSlot) }
                        Tag { visible: win.m.vision === true; text: "vision" }
                        Tag { visible: (win.m.alias || "") !== ""; text: win.m.alias || "" }
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: (win.m.file || "") !== ""
                        text: win.m.file || ""
                        color: Theme.tx2; elide: Text.ElideMiddle
                        font.family: Theme.mono; font.pixelSize: 10
                    }
                    RowLayout {
                        spacing: 8
                        GhostButton { text: "Unload"; icon: "\uE7E8"; enabled: win.hasModel && !Backend.working; onClicked: win.confirmKind = "unload" }
                        GhostButton { text: "Load model…"; icon: "\uE896"; enabled: !Backend.working; onClicked: win.picking = true }
                    }
                }
            }

            // ---------------------------------------------------------------- slots
            Repeater {
                model: Backend.slotList.length            // a count, so the cards stay and only their data moves
                SlotCard {
                    required property int index
                    Layout.fillWidth: true
                    s: Backend.slotList[index] || ({})
                    accent: index === 0 ? Theme.pri : Theme.sec
                    accentKind: index === 0 ? "pri" : "sec"
                }
            }

            // ---------------------------------------------------------------- speed graph
            Card {
                Layout.fillWidth: true
                visible: Backend.routerUp
                implicitHeight: 150
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        SectionLabel { text: "Writing speed · 5 min"; Layout.fillWidth: true }
                        Rectangle { width: 8; height: 8; radius: 4; color: Theme.pri }
                        Text { text: "Tony"; color: Theme.tx2; font.family: Theme.font; font.pixelSize: 10 }
                        Rectangle { width: 8; height: 8; radius: 4; color: Theme.sec; Layout.leftMargin: 6 }
                        Text { text: "Hindsight"; color: Theme.tx2; font.family: Theme.font; font.pixelSize: 10 }
                    }
                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        LineGraph {
                            id: speed
                            anchors.fill: parent
                            gridColor: Theme.grid
                            series: [{ values: Backend.history.tps1 || [], color: String(Theme.sec), fill: false },
                                     { values: Backend.history.tps0 || [], color: String(Theme.pri), fill: true }]
                        }
                        Text {
                            anchors { right: parent.right; top: parent.top }
                            visible: speed.shownMax > 1
                            text: Math.round(speed.shownMax) + " t/s"
                            color: Theme.tx2; font.family: Theme.font; font.pixelSize: 9
                        }
                    }
                }
            }

            // ---------------------------------------------------------------- GPU
            Card {
                Layout.fillWidth: true
                id: gpuCard
                implicitHeight: gpuCol.implicitHeight + 24
                readonly property var g: Backend.gpu
                ColumnLayout {
                    id: gpuCol
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                    spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        SectionLabel { text: "GPU"; Layout.fillWidth: true }
                        Text {
                            text: gpuCard.g.ok ? (gpuCard.g.name || "") : (gpuCard.g.error || "no readings")
                            color: Theme.tx2; font.family: Theme.font; font.pixelSize: 11
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        visible: Backend.gpu.ok === true
                        Text { text: "VRAM"; color: Theme.tx2; font.family: Theme.font; font.pixelSize: 11 }
                        Item { Layout.fillWidth: true }
                        Text {
                            text: Theme.gb(Backend.gpu.vramUsedMB) + " / " + Theme.gb(Backend.gpu.vramTotalMB) + " GB"
                            color: Theme.tx; font.family: Theme.font; font.pixelSize: 12; font.weight: Font.DemiBold
                        }
                    }
                    Bar {
                        Layout.fillWidth: true
                        visible: Backend.gpu.ok === true
                        implicitHeight: 8
                        readonly property real frac: Backend.gpu.vramTotalMB > 0 ? Backend.gpu.vramUsedMB / Backend.gpu.vramTotalMB : 0
                        value: frac
                        fill: frac > 0.97 ? Theme.warn : Theme.pri
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        visible: Backend.gpu.ok === true
                        columns: 3
                        rowSpacing: 8
                        Stat { Layout.fillWidth: true; value: Backend.gpu.load !== undefined ? Backend.gpu.load : "–"; unit: "%"; caption: "Load" }
                        Stat {
                            Layout.fillWidth: true
                            value: Backend.gpu.tempC !== undefined ? Backend.gpu.tempC : "–"; unit: "°C"; caption: "Temperature"
                            valueColor: Backend.gpu.tempC >= 83 ? Theme.warn : Theme.tx
                        }
                        Stat {
                            Layout.fillWidth: true
                            value: Backend.gpu.powerW !== undefined ? Math.round(Backend.gpu.powerW) : "–"
                            unit: Backend.gpu.powerLimitW !== undefined ? "/ " + Math.round(Backend.gpu.powerLimitW) + " W" : "W"; caption: "Power"
                        }
                        Stat { Layout.fillWidth: true; value: Backend.gpu.fan !== undefined ? Backend.gpu.fan : "–"; unit: "%"; caption: "Fan" }
                        Stat { Layout.fillWidth: true; value: Backend.gpu.clockCore !== undefined ? Backend.gpu.clockCore : "–"; unit: "MHz"; caption: "Core clock" }
                        Stat { Layout.fillWidth: true; value: Backend.gpu.clockMem !== undefined ? Backend.gpu.clockMem : "–"; unit: "MHz"; caption: "Memory clock" }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        visible: Backend.gpu.ok === true
                        Rectangle { width: 8; height: 8; radius: 4; color: Theme.pri }
                        Text { text: "Load %"; color: Theme.tx2; font.family: Theme.font; font.pixelSize: 10 }
                        Rectangle { width: 8; height: 8; radius: 4; color: Theme.sec; Layout.leftMargin: 6 }
                        Text { text: "VRAM %"; color: Theme.tx2; font.family: Theme.font; font.pixelSize: 10 }
                        Item { Layout.fillWidth: true }
                    }
                    LineGraph {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 70
                        visible: Backend.gpu.ok === true
                        maxValue: 100
                        gridColor: Theme.grid
                        series: [{ values: Backend.history.vram || [], color: String(Theme.sec), fill: false },
                                 { values: Backend.history.gpuLoad || [], color: String(Theme.pri), fill: true }]
                    }
                }
            }

            // ---------------------------------------------------------------- processes
            Card {
                Layout.fillWidth: true
                implicitHeight: procCol.implicitHeight + 24
                ColumnLayout {
                    id: procCol
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                    spacing: 8
                    SectionLabel { text: "llama.cpp on the CPU" }
                    Repeater {
                        model: 3
                        RowLayout {
                            id: pr
                            required property int index
                            readonly property var modelData: [
                                { name: "Model process", note: "memory committed: model parts in RAM + pagefile" },
                                { name: "Router", note: "" },
                                { name: "Embedder", note: Backend.embed.busy ? "working for Hindsight" : "" }][index]
                            readonly property var p: [Backend.procs.model, Backend.procs.router, Backend.procs.embed][index] || ({})
                            Layout.fillWidth: true
                            spacing: 8
                            Rectangle {
                                width: 8; height: 8; radius: 4
                                color: pr.p.up ? Theme.good : Theme.tx2
                                opacity: pr.p.up ? 1 : 0.4
                            }
                            Column {
                                Layout.fillWidth: true
                                Text { text: pr.modelData.name; color: Theme.tx; font.family: Theme.font; font.pixelSize: 12 }
                                Text {
                                    visible: text !== ""
                                    text: !pr.p.up ? "not running" : pr.modelData.note
                                    color: Theme.tx2; font.family: Theme.font; font.pixelSize: 10
                                }
                            }
                            Text {
                                visible: pr.p.up === true
                                text: (pr.p.ramMB >= 1024 ? Theme.gb(pr.p.ramMB) + " GB" : Math.round(pr.p.ramMB || 0) + " MB")
                                color: Theme.tx; font.family: Theme.font; font.pixelSize: 12; font.weight: Font.DemiBold
                            }
                            Text {
                                visible: pr.p.up === true
                                Layout.preferredWidth: 56
                                horizontalAlignment: Text.AlignRight
                                text: (pr.p.cpu !== undefined ? pr.p.cpu.toFixed(1) : "–") + " % CPU"
                                color: Theme.tx2; font.family: Theme.font; font.pixelSize: 11
                            }
                        }
                    }
                }
            }

            // ---------------------------------------------------------------- controls
            Card {
                Layout.fillWidth: true
                implicitHeight: ctlCol.implicitHeight + 24
                ColumnLayout {
                    id: ctlCol
                    anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                    spacing: 8
                    SectionLabel { text: "Controls" }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        GhostButton { text: "Restart"; icon: "\uE72C"; enabled: !Backend.working && (Backend.routerUp || Backend.embedUp); onClicked: win.confirmKind = "restart" }
                        GhostButton { text: "Stop"; icon: "\uE71A"; danger: true; enabled: !Backend.working && (Backend.routerUp || Backend.embedUp); onClicked: win.confirmKind = "stop" }
                        PrimaryButton { text: "Start"; visible: !Backend.routerUp || !Backend.embedUp; enabled: !Backend.working; onClicked: Backend.startServers() }
                        GhostButton { text: "Web page"; icon: "\uE774"; enabled: Backend.routerUp; onClicked: Backend.openWebPage() }
                    }
                    RowLayout {
                        spacing: 14
                        Text {
                            text: "Restart router only"
                            color: Theme.acc; font.family: Theme.font; font.pixelSize: 11; font.underline: rr.containsMouse
                            MouseArea { id: rr; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; enabled: !Backend.working; onClicked: win.confirmKind = "restart-router" }
                        }
                        Text {
                            text: "Restart embedder only"
                            color: Theme.acc; font.family: Theme.font; font.pixelSize: 11; font.underline: re.containsMouse
                            MouseArea { id: re; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; enabled: !Backend.working; onClicked: win.confirmKind = "restart-embed" }
                        }
                    }
                }
            }
            Item { Layout.preferredHeight: 2 }
        }
    }

    SettingsScreen {
        id: settings
        anchors.fill: parent
        visible: win.settingsOpen
        onBack: win.settingsOpen = false
        onTopToggled: (v) => win.onTop = v
    }

    // ---------------------------------------------------------------- confirm
    Overlay {
        id: confirm
        visible: win.confirmKind !== ""
        onDismissed: win.confirmKind = ""
        readonly property var info: ({
            "restart":        { t: "Restart llama.cpp?", d: "Stops the router, the loaded model and the embedder, then starts them again. The model loads again with the next request (about 20–60 s).", b: "Restart" },
            "restart-router": { t: "Restart the router?", d: "Stops the router and the loaded model, then starts the router again. The embedder keeps running.", b: "Restart router" },
            "restart-embed":  { t: "Restart the embedder?", d: "Stops and starts Hindsight's embedder (CPU). The GPU model is not touched.", b: "Restart embedder" },
            "stop":           { t: "Stop llama.cpp?", d: "Ends the router, the loaded model and the embedder. Tony and Hindsight can't answer until you press Start.", b: "Stop" },
            "unload":         { t: "Unload the model?", d: "Frees the GPU. The router keeps running, and the next request from Tony or Hindsight loads the model again.", b: "Unload" }
        })
        readonly property var cur: info[win.confirmKind] || ({ t: "", d: "", b: "" })
        title: cur.t
        content: [
            Text {
                Layout.fillWidth: true
                text: confirm.cur.d
                color: Theme.tx2; wrapMode: Text.WordWrap
                font.family: Theme.font; font.pixelSize: 12
            },
            Text {
                Layout.fillWidth: true
                readonly property string busy: confirm.visible ? Backend.busyWarning() : ""
                visible: busy !== ""
                text: "In use right now: " + busy + ". That work will be cut off."
                color: Theme.warn; wrapMode: Text.WordWrap
                font.family: Theme.font; font.pixelSize: 12; font.weight: Font.DemiBold
            },
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 6
                spacing: 8
                Item { Layout.fillWidth: true }
                GhostButton { text: "Cancel"; onClicked: win.confirmKind = "" }
                PrimaryButton { text: confirm.cur.b; danger: win.confirmKind === "stop"; onClicked: win.confirmed() }
            }
        ]
    }

    // ---------------------------------------------------------------- model picker
    Overlay {
        id: picker
        visible: win.picking
        title: "Load a model"
        onDismissed: win.picking = false
        content: [
            Text {
                Layout.fillWidth: true
                text: "One model fits on the GPU at a time, so this replaces the loaded one. Tony and Hindsight ask for their own model by name, so their next request loads it back."
                color: Theme.tx2; wrapMode: Text.WordWrap
                font.family: Theme.font; font.pixelSize: 11
            },
            Repeater {
                model: win.picking ? Backend.models : []
                Rectangle {
                    id: mr
                    required property var modelData
                    Layout.fillWidth: true
                    implicitHeight: 40
                    radius: 8
                    color: ma.containsMouse ? Theme.panel2 : "transparent"
                    border.width: 1
                    border.color: mr.modelData.status !== "unloaded" ? Theme.pri : Theme.line
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 10; anchors.rightMargin: 10
                        Column {
                            Layout.fillWidth: true
                            Text { width: parent.width; text: mr.modelData.id; elide: Text.ElideRight; color: Theme.tx; font.family: Theme.font; font.pixelSize: 12 }
                            Text { width: parent.width; text: mr.modelData.alias; elide: Text.ElideRight; color: Theme.tx2; font.family: Theme.font; font.pixelSize: 10 }
                        }
                        Tag { visible: mr.modelData.status !== "unloaded"; text: mr.modelData.status; kind: "pri" }
                    }
                    MouseArea {
                        id: ma
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        enabled: mr.modelData.status === "unloaded"
                        onClicked: { win.picking = false; Backend.loadModel(mr.modelData.id) }
                    }
                }
            },
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                GhostButton { text: "Cancel"; onClicked: win.picking = false }
            }
        ]
    }
}

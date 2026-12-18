import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LlamaSlate

// Settings: view-only for now (llama.cpp presets, what Tony and Hindsight use), plus the panel's own look
Rectangle {
    id: scr
    property int tab: 0
    property var presetList: []
    property var checkRows: []
    property var fileList: ({})
    signal back()
    color: Theme.bg

    function refresh() {
        presetList = Backend.presets()
        checkRows = Backend.crossCheck()
        fileList = Backend.files()
    }
    onVisibleChanged: if (visible) refresh()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            IconButton { icon: "\uE72B"; onClicked: scr.back() }
            Text {
                text: "Settings"
                color: Theme.tx
                font.family: Theme.font; font.pixelSize: 17; font.weight: Font.DemiBold
            }
            Item { Layout.fillWidth: true }
            Tag { text: "view only" }
        }
        Seg {
            Layout.fillWidth: true
            model: [{ value: 0, label: "Models" }, { value: 1, label: "Tony & Hindsight" }, { value: 2, label: "Panel" }]
            current: scr.tab
            onPicked: (v) => scr.tab = v
        }

        ScrollView {
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

            ColumnLayout {
                width: scroll.availableWidth
                spacing: 10

                // ---------------------------------------------------------- Models
                Text {
                    visible: scr.tab === 0
                    Layout.fillWidth: true
                    text: "llama.cpp presets from " + (scr.fileList.presetsFile || "models.ini") + ". The loaded model is first."
                    color: Theme.tx2; wrapMode: Text.WordWrap
                    font.family: Theme.font; font.pixelSize: 11
                }
                Repeater {
                    model: scr.tab === 0 ? scr.presetList : []
                    Card {
                        id: pc
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: pcol.implicitHeight + 24
                        selected: modelData.loaded === true
                        ColumnLayout {
                            id: pcol
                            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                            spacing: 6
                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    Layout.fillWidth: true
                                    text: pc.modelData.global ? "Defaults for every model" : pc.modelData.name
                                    color: Theme.tx; elide: Text.ElideRight
                                    font.family: Theme.font; font.pixelSize: 13; font.weight: Font.DemiBold
                                }
                                Tag { visible: pc.modelData.loaded === true; text: "loaded"; kind: "pri" }
                                Tag { visible: pc.modelData.global === true; text: "[*]" }
                            }
                            Text {
                                visible: (pc.modelData.comment || "") !== ""
                                Layout.fillWidth: true
                                text: pc.modelData.comment || ""
                                color: Theme.tx2; wrapMode: Text.WordWrap
                                font.family: Theme.font; font.pixelSize: 11; font.italic: true
                            }
                            Repeater {
                                model: pc.modelData.keys
                                RowLayout {
                                    id: kr
                                    required property var modelData
                                    Layout.fillWidth: true
                                    spacing: 10
                                    Column {
                                        Layout.preferredWidth: 150
                                        Layout.alignment: Qt.AlignTop
                                        Text {
                                            width: 150
                                            text: kr.modelData.label !== "" ? kr.modelData.label : kr.modelData.key
                                            color: Theme.tx; elide: Text.ElideRight
                                            font.family: Theme.font; font.pixelSize: 12
                                        }
                                        Text {
                                            visible: kr.modelData.label !== ""
                                            text: kr.modelData.key
                                            color: Theme.tx2
                                            font.family: Theme.mono; font.pixelSize: 10
                                        }
                                    }
                                    Column {
                                        Layout.fillWidth: true
                                        Text {
                                            width: parent.width
                                            text: kr.modelData.shown !== undefined ? kr.modelData.shown : kr.modelData.value
                                            color: kr.modelData.exists === false ? Theme.bad : Theme.acc
                                            wrapMode: Text.WrapAnywhere
                                            font.family: Theme.mono; font.pixelSize: 12
                                        }
                                        Text {
                                            width: parent.width
                                            visible: text !== ""
                                            text: kr.modelData.exists === false ? "file not found"
                                                : kr.modelData.sizeGB !== undefined ? kr.modelData.sizeGB.toFixed(1) + " GB" + (kr.modelData.note ? " · " + kr.modelData.note : "")
                                                : kr.modelData.note
                                            color: kr.modelData.exists === false ? Theme.bad : Theme.tx2
                                            wrapMode: Text.WordWrap
                                            font.family: Theme.font; font.pixelSize: 10
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                Card {
                    visible: scr.tab === 0 && Backend.loadedArgs().length > 0
                    Layout.fillWidth: true
                    implicitHeight: argsCol.implicitHeight + 24
                    ColumnLayout {
                        id: argsCol
                        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                        spacing: 6
                        SectionLabel { text: "Command line of the loaded model" }
                        Text {
                            Layout.fillWidth: true
                            text: scr.visible ? Backend.loadedArgs().join("  ") : ""
                            color: Theme.tx2; wrapMode: Text.WrapAnywhere
                            font.family: Theme.mono; font.pixelSize: 10
                        }
                    }
                }

                // ---------------------------------------------------------- Tony & Hindsight
                Text {
                    visible: scr.tab === 1
                    Layout.fillWidth: true
                    text: "What Hermes (Tony) and Hindsight are set to use, checked against the llama.cpp preset. A yellow mark means they don't line up."
                    color: Theme.tx2; wrapMode: Text.WordWrap
                    font.family: Theme.font; font.pixelSize: 11
                }
                Repeater {
                    model: scr.tab === 1 ? ["llama.cpp", "Hermes (Tony)", "Hindsight (memory)"] : []
                    Card {
                        id: groupCard
                        required property string modelData
                        Layout.fillWidth: true
                        implicitHeight: gcol.implicitHeight + 24
                        ColumnLayout {
                            id: gcol
                            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                            spacing: 7
                            SectionLabel { text: groupCard.modelData }
                            Repeater {
                                model: scr.checkRows.filter(r => r.group === groupCard.modelData)
                                RowLayout {
                                    id: cr
                                    required property var modelData
                                    Layout.fillWidth: true
                                    spacing: 8
                                    Rectangle {
                                        Layout.alignment: Qt.AlignTop
                                        Layout.topMargin: 5
                                        width: 8; height: 8; radius: 4
                                        color: cr.modelData.state === "ok" ? Theme.good : cr.modelData.state === "warn" ? Theme.warn : Theme.tx2
                                        opacity: cr.modelData.state === "info" ? 0.5 : 1
                                    }
                                    Text {
                                        Layout.preferredWidth: 140
                                        Layout.alignment: Qt.AlignTop
                                        text: cr.modelData.label
                                        color: Theme.tx; elide: Text.ElideRight
                                        font.family: Theme.font; font.pixelSize: 12
                                    }
                                    Column {
                                        Layout.fillWidth: true
                                        Text {
                                            width: parent.width
                                            text: cr.modelData.value
                                            color: cr.modelData.state === "warn" ? Theme.warn : Theme.acc
                                            wrapMode: Text.WrapAnywhere
                                            font.family: Theme.mono; font.pixelSize: 12
                                        }
                                        Text {
                                            width: parent.width
                                            visible: cr.modelData.note !== ""
                                            text: cr.modelData.note
                                            color: Theme.tx2; wrapMode: Text.WordWrap
                                            font.family: Theme.font; font.pixelSize: 10
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // ---------------------------------------------------------- Panel
                Card {
                    visible: scr.tab === 2
                    Layout.fillWidth: true
                    implicitHeight: lookCol.implicitHeight + 24
                    ColumnLayout {
                        id: lookCol
                        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                        spacing: 10
                        SectionLabel { text: "Colour theme" }
                        Row {
                            spacing: 10
                            Repeater {
                                model: Theme.themeOrder
                                Column {
                                    id: sw
                                    required property string modelData
                                    spacing: 4
                                    Rectangle {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        width: 40; height: 40; radius: 20
                                        border.width: Theme.themeName === sw.modelData ? 3 : 1
                                        border.color: Theme.themeName === sw.modelData ? Theme.tx : Theme.line
                                        gradient: Gradient {
                                            orientation: Gradient.Horizontal
                                            GradientStop { position: 0.5; color: Theme.themes[sw.modelData].pri }
                                            GradientStop { position: 0.51; color: Theme.themes[sw.modelData].sec }
                                        }
                                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: Theme.themeName = sw.modelData }
                                    }
                                    Text {
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        text: Theme.themes[sw.modelData].label
                                        color: Theme.themeName === sw.modelData ? Theme.tx : Theme.tx2
                                        font.family: Theme.font; font.pixelSize: 10
                                    }
                                }
                            }
                        }
                        SectionLabel { text: "Look" }
                        Seg {
                            model: [{ value: "dark", label: "Dark" }, { value: "light", label: "Light" }, { value: "system", label: "System" }]
                            current: Theme.look
                            onPicked: (v) => Theme.look = v
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                Layout.fillWidth: true
                                text: "Always on top"
                                color: Theme.tx; font.family: Theme.font; font.pixelSize: 12
                            }
                            Toggle {
                                checked: Backend.setting("onTop", false) === true
                                onToggled: (v) => { checked = v; Backend.setSetting("onTop", v); scr.topToggled(v) }
                            }
                        }
                    }
                }
                Card {
                    visible: scr.tab === 2
                    Layout.fillWidth: true
                    implicitHeight: filesCol.implicitHeight + 24
                    ColumnLayout {
                        id: filesCol
                        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                        spacing: 6
                        SectionLabel { text: "Read from" }
                        Repeater {
                            model: [["Router", "routerUrl"], ["Embedder", "embedUrl"], ["Presets", "presetsFile"], ["Router log", "routerLog"],
                                    ["Start script", "startScript"], ["Hermes config", "hermesConfig"], ["Hindsight", "hindsightEnv"],
                                    ["Panel settings", "settings"], ["Panel log", "log"]]
                            RowLayout {
                                id: fr
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 8
                                Text {
                                    Layout.preferredWidth: 100
                                    Layout.alignment: Qt.AlignTop
                                    text: fr.modelData[0]
                                    color: Theme.tx2; font.family: Theme.font; font.pixelSize: 11
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: scr.fileList[fr.modelData[1]] || ""
                                    color: Theme.tx; wrapMode: Text.WrapAnywhere
                                    font.family: Theme.mono; font.pixelSize: 10
                                }
                            }
                        }
                        RowLayout {
                            spacing: 8
                            Layout.topMargin: 4
                            GhostButton { text: "Open log folder"; icon: "\uE838"; onClicked: Backend.openLogFolder() }
                            GhostButton { text: "llama.cpp web page"; icon: "\uE774"; onClicked: Backend.openWebPage() }
                        }
                        Text {
                            text: "Llama Slate " + Qt.application.version
                            color: Theme.tx2; font.family: Theme.font; font.pixelSize: 10
                        }
                    }
                }
                Item { Layout.preferredHeight: 4 }
            }
        }
    }
    signal topToggled(bool v)
}

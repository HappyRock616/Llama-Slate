// Llama Slate build standard: the Self Watch / Just Go 5K colour themes and looks (same values as LED Slate).
// Orange + Dark are the defaults.
pragma Singleton
import QtQuick
import LlamaSlate

QtObject {
    id: theme

    property string themeName: Backend.setting("theme", "orange")
    property string look: Backend.setting("look", "dark")
    onThemeNameChanged: Backend.setSetting("theme", themeName)
    onLookChanged: Backend.setSetting("look", look)

    readonly property bool dark: look === "dark" || (look === "system" && Qt.styleHints.colorScheme !== Qt.Light)

    readonly property var themeOrder: ["turquoise", "purple", "orange", "yellow", "forest"]
    readonly property var themes: ({
        turquoise: { label: "Turquoise", pri: "#19D3C5", sec: "#FFD84D", onPri: "#04342C", onSec: "#412402", accD: "#19D3C5", acc2D: "#FFD84D", accL: "#04342C", acc2L: "#412402" },
        purple:    { label: "Purple",    pri: "#BD93F9", sec: "#7CC8FF", onPri: "#26215C", onSec: "#042C53", accD: "#C5A0FA", acc2D: "#7CC8FF", accL: "#26215C", acc2L: "#042C53" },
        orange:    { label: "Orange",    pri: "#FF8A1F", sec: "#4DABF7", onPri: "#412402", onSec: "#042C53", accD: "#FF993B", acc2D: "#68B8F8", accL: "#412402", acc2L: "#042C53" },
        yellow:    { label: "Yellow",    pri: "#F5B841", sec: "#2E9E5B", onPri: "#412402", onSec: "#E8F5EC", accD: "#F5B841", acc2D: "#77C094", accL: "#412402", acc2L: "#16202A" },
        forest:    { label: "Forest",    pri: "#2E9E5B", sec: "#F5B841", onPri: "#E8F5EC", onSec: "#412402", accD: "#77C094", acc2D: "#F5B841", accL: "#16202A", acc2L: "#412402" }
    })
    readonly property var t: themes[themeName] !== undefined ? themes[themeName] : themes.orange

    readonly property color pri:   t.pri
    readonly property color sec:   t.sec
    readonly property color onPri: t.onPri
    readonly property color onSec: t.onSec
    readonly property color acc:   dark ? t.accD : t.accL      // theme colour as small text
    readonly property color acc2:  dark ? t.acc2D : t.acc2L

    readonly property color bg:     dark ? "#0B0B0B" : "#F7F6F2"
    readonly property color panel:  dark ? "#16324A" : "#FFFFFF"
    readonly property color panel2: dark ? "#1F4766" : "#E9EEF2"
    readonly property color line:   dark ? Qt.rgba(241/255, 239/255, 232/255, 0.10) : Qt.rgba(22/255, 32/255, 42/255, 0.12)
    readonly property color tx:     dark ? "#F1EFE8" : "#16202A"
    readonly property color tx2:    dark ? "#B4B2A9" : "#5F5E5A"
    readonly property color track:  dark ? "#0F2436" : "#E2E1DB"
    readonly property color grid:   dark ? Qt.rgba(241/255, 239/255, 232/255, 0.08) : Qt.rgba(22/255, 32/255, 42/255, 0.08)

    // Status colours, the same in every theme
    readonly property color good: "#34C759"
    readonly property color warn: "#E0A100"
    readonly property color bad:  "#FF453A"

    readonly property string font: "Segoe UI"
    readonly property string mono: "Cascadia Mono"
    readonly property string icons: "Segoe MDL2 Assets"
    readonly property int radius: 12

    // Number formatting shared by every card
    function tokens(n) {
        if (n === undefined || n === null || isNaN(n)) return "–"
        if (n >= 1000000) return (n / 1000000).toFixed(1) + "M"
        if (n >= 10000) return (n / 1000).toFixed(n >= 100000 ? 0 : 1) + "K"
        return Math.round(n).toLocaleString(Qt.locale("en_US"), "f", 0)
    }
    function rate(r) { return r === undefined || r === null ? "–" : (r >= 100 ? Math.round(r) : r.toFixed(1)) }
    function gb(mb) { return mb === undefined ? "–" : (mb / 1024).toFixed(1) }
    function ago(s) {
        if (s === undefined || s < 0) return "earlier"
        if (s < 60) return s + " s ago"
        if (s < 3600) return Math.floor(s / 60) + " min ago"
        return Math.floor(s / 3600) + " h ago"
    }
}

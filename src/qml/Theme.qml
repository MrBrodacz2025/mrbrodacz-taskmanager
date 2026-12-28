pragma Singleton
import QtQuick
import org.kde.kirigami as Kirigami

// Premium dark/light palette with system-follow option.
// Accent color is user-configurable (Settings.accentColor).
QtObject {
    id: root

    readonly property string themeMode: Settings.theme // system | dark | light
    readonly property bool dark: themeMode === "dark"
        ? true
        : themeMode === "light" ? false
        : Kirigami.ColorUtils.brightnessForColor(Kirigami.Theme.backgroundColor) === Kirigami.ColorUtils.Black

    // spec palette (dark) with derived light values
    readonly property color background: dark ? "#0B0D10" : "#F1F2F4"
    readonly property color panel:      dark ? "#11141A" : "#E4E6EA"
    readonly property color card:       dark ? "#181C23" : "#FAFBFC"
    readonly property color cardHover:  dark ? "#1F242D" : "#EFF1F4"
    readonly property color outline:    dark ? "#292E38" : "#D6DAE0"
    readonly property color text:       dark ? "#F1F4F8" : "#17191D"
    readonly property color subtext:    dark ? "#9298A3" : "#5A606B"
    readonly property color accent:     Settings.accentColor
    readonly property color danger:     dark ? "#FF5A5A" : "#C0392B"
    readonly property color warning:    dark ? "#F1C40F" : "#B7950B"
    readonly property color success:    dark ? "#2ECC71" : "#1E8449"
    readonly property color info:       dark ? "#4AA3FF" : "#2471A3"

    // Per-subsystem chart colors (design system 2.0): each resource is
    // instantly recognizable by its line color. User-configurable in
    // Settings → Monitorowanie; defaults live in SettingsController.
    readonly property var chartPalette: Settings.chartColors
    readonly property color cpuColor:   chartPalette.cpu   || "#FF7800"
    readonly property color memColor:   chartPalette.mem   || "#3D8BFF"
    readonly property color swapColor:  chartPalette.swap  || "#7FA6E8"
    readonly property color gpuColor:   chartPalette.gpu   || "#A855F7"
    readonly property color vramColor:  chartPalette.vram  || "#C89BFF"
    readonly property color diskColor:  chartPalette.disk  || "#14B8A6"
    readonly property color ethColor:   chartPalette.eth   || "#22C55E"
    readonly property color wifiColor:  chartPalette.wifi  || "#22D3EE"
    readonly property color temperatureColor: chartPalette.temp || "#F97316"

    readonly property color cardTranslucent: dark ? Qt.rgba(0.094, 0.106, 0.129, 0.85)
                                                  : Qt.rgba(1, 1, 1, 0.80)

    readonly property int radiusBig: 14
    readonly property int radius: 12
    readonly property int radiusSmall: 10

    readonly property int animMs: 160 // design-system motion duration (120–200 ms)

    readonly property int pageMargin: 24
    readonly property int gridSpacing: 14

    readonly property font h1: Qt.font({ family: Kirigami.Theme.defaultFont.family, pixelSize: 26, weight: Font.DemiBold })
    readonly property font h2: Qt.font({ family: Kirigami.Theme.defaultFont.family, pixelSize: 18, weight: Font.Medium })
    readonly property font body: Kirigami.Theme.defaultFont
    readonly property font mono: Qt.font({ family: "monospace", pixelSize: 13 })

    function usageColor(p) { // 0..100
        if (p >= 90) return danger
        if (p >= 70) return warning
        return accent
    }
    function tempColor(c) { // celsius
        if (c >= 85) return danger
        if (c >= 70) return warning
        return success
    }
}

import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// Sensor table + history chart section (mockup 02, docs/EXPANSION_PLAN.md).
// Reads Monitor.sensors directly; filters by `kind` when set.
// Shows min/max columns with §4 row-15 note, fan table or §4 row 8/14 fallback,
// and a CPU temperature history LineChartItem.
ColumnLayout {
    id: root
    // Filter to one hwmon kind ("cpu", "gpu", "drive", "wifi", "nic", "motherboard");
    // "" = all sensors.
    property string kind: ""
    // Show the temperature history LineChartItem below the table.
    property bool showChart: true

    readonly property var sensorRows: kind.length > 0
        ? Monitor.sensors.sensors.filter(s => String(s.kind) === kind)
        : Monitor.sensors.sensors

    spacing: 10

    // ---- sensor DataTable ---------------------------------------------------
    DataTable {
        Layout.fillWidth: true
        visible: root.sensorRows.length > 0
        model: root.sensorRows
        columns: [
            { key: "label", label: qsTr("Sensor"),    weight: 3, minWidth: 120 },
            { key: "chip",  label: qsTr("Chip"),      weight: 2, minWidth: 80  },
            { key: "value", label: qsTr("Current"),   weight: 1, minWidth: 76, align: "right" },
            { key: "min",   label: qsTr("Min"),       weight: 1, minWidth: 76, align: "right" },
            { key: "max",   label: qsTr("Max"),       weight: 1, minWidth: 76, align: "right" }
        ]
        cellValue: function (rowIndex, key) {
            const s = root.sensorRows[rowIndex]
            if (s === undefined) return ""
            if (key === "value")
                return App.fmtTemp(Number(s.value)) + " " + String(s.unit ?? "°C")
            if (key === "min")
                return Number(s.min) >= 0 ? App.fmtTemp(Number(s.min)) : "—"
            if (key === "max")
                return Number(s.max) >= 0 ? App.fmtTemp(Number(s.max)) : "—"
            return String(s[key] ?? "")
        }
    }

    // Empty-sensor fallback: §4 row 14 for motherboard group, general otherwise.
    UnavailableNotice {
        Layout.fillWidth: true
        visible: root.sensorRows.length === 0
        title: qsTr("Temperatures")
        reason: kind === "motherboard"
            ? qsTr("No motherboard sensor driver is loaded")
            : qsTr("No hwmon temperature channels were exported by the loaded drivers.")
        hint: kind === "motherboard"
            ? qsTr("Loading it87 or nct677x would expose motherboard channels.")
            : qsTr("Install or load the kernel sensor modules (for example k10temp) to populate this list.")
    }

    // §4 row 15: clarify that min/max is since-app-start, not since-boot.
    Text {
        visible: root.sensorRows.length > 0
        text: qsTr("Min. / Max. values are tracked since app start.")
        font.pixelSize: 11
        color: Theme.subtext
    }

    // ---- fans ---------------------------------------------------------------
    Repeater {
        model: Monitor.sensors.fans
        delegate: Rectangle {
            required property var modelData
            property var f: modelData
            Layout.fillWidth: true
            implicitHeight: 34
            radius: Theme.radiusSmall
            color: Theme.card
            border.width: 1
            border.color: Theme.outline
            RowLayout {
                anchors { fill: parent; leftMargin: 12; rightMargin: 12 }
                spacing: 8
                Text {
                    text: String(f.label ?? "")
                    font.pixelSize: 12; color: Theme.text
                    Layout.fillWidth: true; elide: Text.ElideRight
                }
                Text {
                    visible: String(f.chip ?? "").length > 0
                    text: String(f.chip)
                    font.family: "monospace"; font.pixelSize: 10; color: Theme.subtext
                }
                // §4 row 15 for fan min/max
                Text {
                    text: Number(f.rpm) >= 0 ? Math.round(Number(f.rpm)) + " RPM" : "—"
                    font.family: "monospace"; font.pixelSize: 12; font.bold: true
                    color: Theme.accent
                    Layout.preferredWidth: 90; horizontalAlignment: Text.AlignRight
                }
                Text {
                    text: Number(f.min) >= 0 ? App.fmtNum(Number(f.min), 0) : "—"
                    font.family: "monospace"; font.pixelSize: 11; color: Theme.subtext
                    Layout.preferredWidth: 56; horizontalAlignment: Text.AlignRight
                }
                Text {
                    text: Number(f.max) >= 0 ? App.fmtNum(Number(f.max), 0) : "—"
                    font.family: "monospace"; font.pixelSize: 11; color: Theme.subtext
                    Layout.preferredWidth: 56; horizontalAlignment: Text.AlignRight
                }
            }
        }
    }

    // §4 rows 8 + 9: fan list is genuinely empty on this host.
    UnavailableNotice {
        Layout.fillWidth: true
        visible: Monitor.sensors.fans.length === 0
        title: qsTr("Fans")
        reason: qsTr("No fan sensor is exposed")
        hint: qsTr("A motherboard sensor driver exporting fan channels (it87, nct677x) would add them.")
    }

    // §4 row 9: chart fallback when no fan data
    Text {
        visible: Monitor.sensors.fans.length === 0
        text: qsTr("Fan speed history unavailable on this board")
        font.pixelSize: 11; color: Theme.subtext; opacity: 0.75
    }

    // ---- CPU temperature history chart --------------------------------------
    // LineChartItem is registered as a QML type by src/ui/LineChartItem.h.
    Loader {
        Layout.fillWidth: true
        Layout.preferredHeight: 120
        active: root.showChart && Monitor.sensors.tempHistory.length > 1
        visible: active
        sourceComponent: Component {
            LineChartItem {
                Layout.fillWidth: true
                windowSeconds: Settings.historySeconds
                series: [Monitor.sensors.tempHistory]
                lineColor: Theme.warning
                axisUnit: "°C"
                showGrid: true
                showFill: true
            }
        }
    }
}

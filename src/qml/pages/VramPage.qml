import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// VRAM detail (design 2.0): video memory usage history + per-process consumers.
Flickable {
    id: root
    contentHeight: col.height + 2 * Theme.pageMargin
    boundsBehavior: Flickable.DragOverBounds
    clip: true

    // pid -> MiB, biggest first, top 10
    readonly property var topUsers: {
        const m = Monitor.gpu.processUsage
        const rows = Object.keys(m).map(pid => ({ pid: pid, mb: Number(m[pid].memKb || 0) }))
                             .filter(r => r.mb > 0)
                             .sort((a, b) => b.mb - a.mb)
        return rows.slice(0, 10)
    }

    ColumnLayout {
        id: col
        x: Theme.pageMargin
        y: Theme.pageMargin
        width: root.width - 2 * Theme.pageMargin
        spacing: Theme.gridSpacing

        PageHeader {
            title: qsTr("Video memory (VRAM)")
            subtitle: Monitor.gpu.devices.length ? Monitor.gpu.devices[0].name : qsTr("no GPU data")
            actionsData: [rangePicker]
        }

        RangePicker { id: rangePicker }

        GridLayout {
            Layout.fillWidth: true
            columns: root.width > 1100 ? 4 : root.width > 620 ? 2 : 1
            rowSpacing: Theme.gridSpacing
            columnSpacing: Theme.gridSpacing

            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 110
                title: qsTr("Used")
                iconSource: "memory"
                tint: Theme.vramColor
                valueText: Monitor.gpu.vramTotal > 0 ? App.fmtBytes(Monitor.gpu.vramUsed) : "—"
                progress: Monitor.gpu.vramTotal > 0 ? 100 * Monitor.gpu.vramUsed / Monitor.gpu.vramTotal : -1
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 110
                title: qsTr("Free")
                iconSource: "memory"
                tint: Theme.text
                valueText: Monitor.gpu.vramTotal > 0 ? App.fmtBytes(Monitor.gpu.vramTotal - Monitor.gpu.vramUsed) : "—"
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 110
                title: qsTr("Total")
                iconSource: "drive-multidisk"
                tint: Theme.text
                valueText: Monitor.gpu.vramTotal > 0 ? App.fmtBytes(Monitor.gpu.vramTotal) : "—"
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 110
                title: qsTr("Usage")
                iconSource: "speedometer"
                tint: Theme.vramColor
                valueText: Monitor.gpu.vramTotal > 0
                    ? App.fmtNum(100 * Monitor.gpu.vramUsed / Monitor.gpu.vramTotal, 0) + " %" : "—"
                series: Monitor.gpu.vramHistory
                chartMax: 100
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gridSpacing

            Panel {
                Layout.fillWidth: true
                Layout.minimumHeight: 280
                title: qsTr("VRAM occupancy (last %1 s)").arg(Monitor.historySeconds)
                iconSource: "office-chart-bar"
                tint: Theme.vramColor
                LineChartItem {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 210
                    series: Monitor.gpu.vramHistory
                    lineColor: Theme.vramColor
                    areaColor: Qt.alpha(Theme.vramColor, 0.22)
                    showGrid: true
                    lineWidth: 2
                    maxValue: 100
                    axisUnit: " %"
                    windowSeconds: Monitor.historySeconds
                }
            }

            Panel {
                Layout.preferredWidth: Math.min(root.width * 0.36, 520)
                Layout.minimumWidth: 280
                Layout.minimumHeight: 280
                title: qsTr("Processes using VRAM")
                iconSource: "system-run"
                tint: Theme.vramColor
                visible: root.topUsers.length > 0
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 5
                    Repeater {
                        model: root.topUsers.length
                        delegate: RowLayout {
                            id: vramProcRow
                            required property int index
                            readonly property var d: root.topUsers[index]
                            Layout.fillWidth: true
                            spacing: 8
                            Text { text: d.pid; font.family: "monospace"; font.pixelSize: 11; color: Theme.subtext; Layout.preferredWidth: 52 }
                            Meter {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 5
                                value: Monitor.gpu.vramTotal > 0 ? Math.min(100, d.mb * 1024 * 1024 / Monitor.gpu.vramTotal * 100) : 0
                                overrideColor: Theme.vramColor
                                autoColor: false
                            }
                            Text { text: App.fmtBytes(d.mb * 1024 * 1024); font.pixelSize: 11; color: Theme.text }
                        }
                    }
                }
            }

            Panel {
                Layout.preferredWidth: Math.min(root.width * 0.36, 520)
                Layout.minimumWidth: 280
                title: qsTr("Processes using VRAM")
                iconSource: "system-run"
                tint: Theme.vramColor
                visible: root.topUsers.length === 0
                Text {
                    Layout.fillWidth: true
                    text: Monitor.gpu.vramTotal > 0
                        ? qsTr("No process reports VRAM usage right now.")
                        : qsTr("VRAM telemetry is unavailable on this GPU.")
                    font.pixelSize: 12
                    color: Theme.subtext
                    wrapMode: Text.WordWrap
                }
            }
        }
    }
}

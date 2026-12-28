import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// SWAP detail (design 2.0): swap + ZRAM only — no GPU data lives here.
Flickable {
    id: root
    contentHeight: col.height + 2 * Theme.pageMargin
    boundsBehavior: Flickable.DragOverBounds
    clip: true

    ColumnLayout {
        id: col
        x: Theme.pageMargin
        y: Theme.pageMargin
        width: root.width - 2 * Theme.pageMargin
        spacing: Theme.gridSpacing

        PageHeader {
            title: qsTr("Swap memory")
            subtitle: qsTr("SWAP and ZRAM — independent from RAM and GPU views")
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
                title: qsTr("Swap used")
                iconSource: "document-swap"
                tint: Theme.swapColor
                valueText: Monitor.mem.swapTotal > 0 ? App.fmtBytes(Monitor.mem.swapUsed) : qsTr("disabled")
                progress: Monitor.mem.swapPercent
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 110
                title: qsTr("Swap total")
                iconSource: "drive-multidisk"
                tint: Theme.text
                valueText: Monitor.mem.swapTotal > 0 ? App.fmtBytes(Monitor.mem.swapTotal) : "0"
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 110
                title: qsTr("ZRAM used")
                iconSource: "memory"
                tint: Theme.memColor
                valueText: Monitor.mem.zramTotal > 0 ? App.fmtBytes(Monitor.mem.zramUsed) : qsTr("none")
                progress: Monitor.mem.zramTotal > 0 ? 100 * Monitor.mem.zramUsed / Monitor.mem.zramTotal : 0
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 110
                title: qsTr("ZRAM size")
                iconSource: "memory"
                tint: Theme.text
                valueText: Monitor.mem.zramTotal > 0 ? App.fmtBytes(Monitor.mem.zramTotal) : qsTr("none")
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gridSpacing

            Panel {
                Layout.fillWidth: true
                Layout.minimumHeight: 260
                title: qsTr("Swap usage (last %1 s)").arg(Monitor.historySeconds)
                iconSource: "office-chart-bar"
                tint: Theme.swapColor
                LineChartItem {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 190
                    series: Monitor.mem.swapHistory
                    lineColor: Theme.swapColor
                    areaColor: Qt.alpha(Theme.swapColor, 0.25)
                    showGrid: true
                    lineWidth: 2
                    maxValue: 100
                    axisUnit: " %"
                    windowSeconds: Monitor.historySeconds
                }
            }

            Panel {
                Layout.preferredWidth: Math.min(root.width * 0.34, 480)
                Layout.minimumWidth: 260
                Layout.minimumHeight: 260
                title: qsTr("Details")
                iconSource: "help-about"
                tint: Theme.swapColor
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 7
                    KVRow { label: qsTr("Swap total"); value: Monitor.mem.swapTotal > 0 ? App.fmtBytes(Monitor.mem.swapTotal) : qsTr("disabled") }
                    KVRow { label: qsTr("Swap free"); value: Monitor.mem.swapTotal > 0 ? App.fmtBytes(Monitor.mem.swapTotal - Monitor.mem.swapUsed) : "—" }
                    KVRow { label: qsTr("Swap load"); value: Monitor.mem.swapTotal > 0 ? App.fmtNum(Monitor.mem.swapPercent, 1) + " %" : "—" }
                    KVRow { label: qsTr("ZRAM device"); value: Monitor.mem.zramTotal > 0 ? "/dev/zram0" : qsTr("not present") }
                    KVRow { label: qsTr("ZRAM used"); value: Monitor.mem.zramTotal > 0 ? App.fmtBytes(Monitor.mem.zramUsed) : "—" }
                    KVRow {
                        label: qsTr("ZRAM fill")
                        value: Monitor.mem.zramTotal > 0
                            ? App.fmtNum(100 * Monitor.mem.zramUsed / Monitor.mem.zramTotal, 0) + " %" : "—"
                    }
                }
            }
        }
    }
}

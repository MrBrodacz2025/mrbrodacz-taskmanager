import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// CPU detail (design 2.0): usage, per-thread charts, clocks, temp, facts.
Flickable {
    id: root
    contentHeight: col.height + 2 * Theme.pageMargin
    boundsBehavior: Flickable.DragOverBounds
    clip: true
    signal navigate(int page)

    readonly property var det: Monitor.cpu.details

    ColumnLayout {
        id: col
        x: Theme.pageMargin
        y: Theme.pageMargin
        width: root.width - 2 * Theme.pageMargin
        spacing: Theme.gridSpacing

        PageHeader {
            title: qsTr("Processor (CPU)")
            subtitle: [det.model || "—",
                       qsTr("%1 cores / %2 threads").arg(det.physCores || "?").arg(Monitor.cpu.cores)]
                      .join(" · ")
            actionsData: [rangePicker]
        }

        RangePicker { id: rangePicker }

        // ---- summary cards ---------------------------------------------------
        GridLayout {
            Layout.fillWidth: true
            columns: root.width > 1100 ? 4 : root.width > 620 ? 2 : 1
            rowSpacing: Theme.gridSpacing
            columnSpacing: Theme.gridSpacing

            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: qsTr("Usage")
                iconSource: "office-chart-line"
                tint: Theme.cpuColor
                valueText: Monitor.cpu.usage < 0 ? "—" : App.fmtNum(Monitor.cpu.usage, 0) + " %"
                series: Monitor.cpu.usageHistory
                chartMax: 100
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: qsTr("Clock")
                iconSource: "speedometer"
                tint: Theme.cpuColor
                valueText: Monitor.cpu.freqMhz > 0 ? App.fmtNum(Monitor.cpu.freqMhz / 1000, 2) + " GHz" : "—"
                subText: Monitor.cpu.maxFreqMhz > 0
                    ? qsTr("max %1 GHz").arg(App.fmtNum(Monitor.cpu.maxFreqMhz / 1000, 2)) : ""
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: qsTr("Temperature")
                iconSource: "speedometer"
                tint: Theme.temperatureColor
                valueText: App.fmtTemp(Monitor.sensors.cpuTemp)
                series: Monitor.sensors.tempHistory
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: qsTr("Processes")
                iconSource: "system-run"
                tint: Theme.cpuColor
                valueText: String(Monitor.sensors.processCount)
                subText: qsTr("uptime %1").arg(App.fmtDuration(Monitor.sensors.uptimeSeconds))
            }
        }

        // ---- main chart + facts ----------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gridSpacing

            Panel {
                Layout.fillWidth: true
                Layout.preferredWidth: root.width * 0.62
                Layout.minimumHeight: 280
                title: qsTr("Processor usage (last %1 s)").arg(Monitor.historySeconds)
                iconSource: "office-chart-bar"
                tint: Theme.cpuColor
                LineChartItem {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 200
                    series: Monitor.cpu.usageHistory
                    lineColor: Theme.cpuColor
                    areaColor: Qt.alpha(Theme.cpuColor, 0.20)
                    showGrid: true
                    lineWidth: 2
                    maxValue: 100
                    axisUnit: " %"
                    windowSeconds: Monitor.historySeconds
                }
            }

            Panel {
                Layout.preferredWidth: root.width * 0.30
                Layout.minimumWidth: 260
                Layout.minimumHeight: 280
                title: qsTr("Processor details")
                iconSource: "cpu"
                tint: Theme.cpuColor
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 7
                    KVRow { label: qsTr("Model"); value: det.model || "—" }
                    KVRow { label: qsTr("Architecture"); value: det.arch || "—" }
                    KVRow { label: qsTr("Physical cores"); value: det.physCores ? String(det.physCores) : "—" }
                    KVRow { label: qsTr("Logical threads"); value: String(Monitor.cpu.cores) }
                    KVRow { label: qsTr("Base clock"); value: det.baseMhz ? App.fmtNum(det.baseMhz / 1000, 2) + " GHz" : "—" }
                    KVRow { label: qsTr("Boost clock"); value: Monitor.cpu.maxFreqMhz > 0 ? App.fmtNum(Monitor.cpu.maxFreqMhz / 1000, 2) + " GHz" : "—" }
                    KVRow { label: qsTr("L3 cache"); value: det.l3Kib ? App.fmtBytes(det.l3Kib * 1024) : "—" }
                    KVRow { label: qsTr("Virtualization"); value: det.virt ? qsTr("Enabled") : qsTr("Disabled") }
                    KVRow { label: qsTr("Load average"); value: "%1 · %2 · %3".arg(App.fmtNum(Monitor.cpu.load1, 2)).arg(App.fmtNum(Monitor.cpu.load5, 2)).arg(App.fmtNum(Monitor.cpu.load15, 2)) }
                    KVRow { label: qsTr("Uptime"); value: App.fmtDuration(Monitor.sensors.uptimeSeconds) }
                }
            }
        }

        // ---- per-thread mini charts -------------------------------------------
        Panel {
            Layout.fillWidth: true
            title: qsTr("Logical threads (0 – %1)").arg(Math.max(Monitor.cpu.cores - 1, 0))
            iconSource: "view-choose"
            tint: Theme.cpuColor
            GridLayout {
                Layout.fillWidth: true
                columns: root.width > 1500 ? 6 : root.width > 1100 ? 5 : root.width > 700 ? 3 : 2
                rowSpacing: 8
                columnSpacing: 8
                Repeater {
                    model: Monitor.cpu.perCoreHistory
                    delegate: Rectangle {
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        Layout.preferredHeight: 62
                        radius: Theme.radiusSmall
                        color: Theme.cardHover
                        border.width: 1
                        border.color: Theme.outline
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 6
                            spacing: 2
                            RowLayout {
                                Layout.fillWidth: true
                                Text { text: String(index); font.pixelSize: 11; font.bold: true; color: Theme.subtext }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: Monitor.cpu.perCore[index] !== undefined
                                        ? App.fmtNum(Monitor.cpu.perCore[index], 0) + " %" : "—"
                                    font.pixelSize: 11
                                    color: Theme.cpuColor
                                }
                            }
                            LineChartItem {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                series: modelData
                                lineColor: Theme.cpuColor
                                areaColor: Qt.alpha(Theme.cpuColor, 0.18)
                                showGrid: false
                                lineWidth: 1.4
                                maxValue: 100
                            }
                        }
                    }
                }
            }
        }
    }
}

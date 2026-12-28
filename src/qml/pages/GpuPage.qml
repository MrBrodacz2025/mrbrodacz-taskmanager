import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// GPU detail (design 2.0): one section per graphics card (multi-GPU ready).
Flickable {
    id: root
    contentHeight: col.height + 2 * Theme.pageMargin
    boundsBehavior: Flickable.DragOverBounds
    clip: true

    readonly property var gpus: Monitor.gpu.devices
    readonly property int gpuCount: gpus.length

    ColumnLayout {
        id: col
        x: Theme.pageMargin
        y: Theme.pageMargin
        width: root.width - 2 * Theme.pageMargin
        spacing: Theme.gridSpacing

        PageHeader {
            title: qsTr("Graphics card (GPU)")
            subtitle: gpus.length
                ? gpus.map(d => d.name).join(" + ")
                : qsTr("no GPU data")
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
                Layout.minimumHeight: 116
                title: qsTr("Utilization")
                iconSource: "video-x-generic"
                tint: Theme.gpuColor
                valueText: Monitor.gpu.utilization < 0 ? "—" : App.fmtNum(Monitor.gpu.utilization, 0) + " %"
                series: Monitor.gpu.utilHistory
                chartMax: 100
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: qsTr("Temperature")
                iconSource: "speedometer"
                tint: Theme.temperatureColor
                valueText: App.fmtTemp(Monitor.gpu.temperature)
                series: Monitor.gpu.tempHistory
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: "VRAM"
                iconSource: "memory"
                tint: Theme.vramColor
                valueText: Monitor.gpu.vramTotal > 0
                    ? App.fmtNum(100 * Monitor.gpu.vramUsed / Monitor.gpu.vramTotal, 0) + " %" : "—"
                subText: Monitor.gpu.vramTotal > 0
                    ? "%1 / %2".arg(App.fmtBytes(Monitor.gpu.vramUsed)).arg(App.fmtBytes(Monitor.gpu.vramTotal)) : ""
                series: Monitor.gpu.vramHistory
                chartMax: 100
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: qsTr("Power")
                iconSource: "utilities-energy-monitor"
                tint: Theme.gpuColor
                valueText: Monitor.gpu.powerWatts > 0 ? App.fmtNum(Monitor.gpu.powerWatts, 1) + " W" : "—"
                subText: Monitor.gpu.powerLimit > 0 ? qsTr("limit %1 W").arg(App.fmtNum(Monitor.gpu.powerLimit, 0)) : ""
                series: Monitor.gpu.powerHistory
            }
        }

        // ---- per-card sections -------------------------------------------------
        Repeater {
            // Count model: the device list is a new array every tick, which made the
            // Repeater rebuild each card section per second - restarting the VRAM bar
            // animation and re-drawing the utilization chart from an empty series.
            model: root.gpuCount
            delegate: ColumnLayout {
                id: gpuCard
                required property int index
                readonly property var d: index < root.gpus.length ? root.gpus[index] : {}
                visible: index < root.gpus.length
                Layout.fillWidth: true
                spacing: Theme.gridSpacing

                SectionTitle {
                    text: index === 0 && root.gpus.length > 1
                        ? "%1 (%2)".arg(d.name).arg(qsTr("primary"))
                        : d.name
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.gridSpacing

                    Panel {
                        Layout.fillWidth: true
                        Layout.minimumHeight: 300
                        title: qsTr("Core utilization (last %1 s)").arg(Monitor.historySeconds)
                        iconSource: "office-chart-bar"
                        tint: Theme.gpuColor
                        visible: root.gpus.length === 1 || index === 0
                        LineChartItem {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 220
                            series: Monitor.gpu.utilHistory
                            lineColor: Theme.gpuColor
                            areaColor: Qt.alpha(Theme.gpuColor, 0.22)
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
                        Layout.minimumHeight: 300
                        title: qsTr("Card information")
                        iconSource: "help-about"
                        tint: Theme.gpuColor
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 7
                            KVRow { label: qsTr("Model"); value: d.name || "—" }
                            KVRow { label: qsTr("Driver"); value: d.driver || "—" }
                            KVRow { label: qsTr("Source"); value: d.backend || "—" }
                            KVRow { label: qsTr("Core clock"); value: d.gpuClock > 0 ? Math.round(d.gpuClock) + " MHz" : "—" }
                            KVRow { label: qsTr("Memory clock"); value: d.memClock > 0 ? Math.round(d.memClock) + " MHz" : "—" }
                            KVRow { label: qsTr("Temperature"); value: App.fmtTemp(d.temperature); valueColor: Theme.tempColor(d.temperature) }
                            KVRow { label: qsTr("Fan"); value: d.fanPercent >= 0 ? App.fmtNum(d.fanPercent, 0) + " %" : "—" }
                            KVRow { label: qsTr("Power"); value: d.powerWatts > 0
                                ? "%1 W / %2 W".arg(App.fmtNum(d.powerWatts, 1)).arg(d.powerLimit > 0 ? App.fmtNum(d.powerLimit, 0) : "—") : "—" }
                            KVRow { label: qsTr("Memory utilization"); value: d.memUtilization >= 0 ? App.fmtNum(d.memUtilization, 0) + " %" : "—" }
                        }
                    }
                }

                Panel {
                    Layout.fillWidth: true
                    title: qsTr("Video memory (VRAM)")
                    iconSource: "memory"
                    tint: Theme.vramColor
                    visible: d.vramTotal > 0
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text {
                            text: "%1 / %2".arg(App.fmtBytes(d.vramUsed)).arg(App.fmtBytes(d.vramTotal))
                            font: Qt.font({ pixelSize: 18, weight: Font.DemiBold })
                            color: Theme.vramColor
                        }
                        Item { Layout.fillWidth: true }
                        Text {
                            text: App.fmtNum(100 * d.vramUsed / d.vramTotal, 0) + " %"
                            font.pixelSize: 13
                            color: Theme.subtext
                        }
                    }
                    Meter {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 8
                        value: d.vramTotal > 0 ? 100 * d.vramUsed / d.vramTotal : 0
                        overrideColor: Theme.vramColor
                        autoColor: false
                    }
                }
            }
        }

        Panel {
            Layout.fillWidth: true
            visible: root.gpus.length === 0
            title: qsTr("No graphics card data")
            iconSource: "dialog-warning"
            tint: Theme.warning
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: Monitor.gpu.nvmlError !== ""
                    ? qsTr("NVIDIA monitoring is unavailable: %1").arg(Monitor.gpu.nvmlError)
                    : qsTr("No supported GPU telemetry was found on this system.")
                font.pixelSize: 12
                color: Theme.subtext
            }
        }
    }
}

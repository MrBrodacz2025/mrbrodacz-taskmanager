import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// RAM detail (design 2.0): usage, composition, swap/ZRAM, facts.
Flickable {
    id: root
    contentHeight: col.height + 2 * Theme.pageMargin
    boundsBehavior: Flickable.DragOverBounds
    clip: true

    readonly property real compTotal: Math.max(Monitor.mem.total, 1)

    ColumnLayout {
        id: col
        x: Theme.pageMargin
        y: Theme.pageMargin
        width: root.width - 2 * Theme.pageMargin
        spacing: Theme.gridSpacing

        PageHeader {
            title: qsTr("Memory (RAM)")
            subtitle: "%1 · %2".arg(App.hostname()).arg(App.prettyName())
            actionsData: [rangePicker]
        }

        RangePicker { id: rangePicker }

        // ---- summary cards ----------------------------------------------------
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
                tint: Theme.memColor
                valueText: App.fmtBytes(Monitor.mem.used)
                progress: Monitor.mem.usagePercent
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 110
                title: qsTr("Available")
                iconSource: "memory"
                tint: Theme.text
                valueText: App.fmtBytes(Monitor.mem.available)
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 110
                title: qsTr("Total")
                iconSource: "drive-multidisk"
                tint: Theme.text
                valueText: App.fmtBytes(Monitor.mem.total)
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 110
                title: qsTr("Usage")
                iconSource: "speedometer"
                tint: Theme.memColor
                valueText: App.fmtNum(Monitor.mem.usagePercent, 0) + " %"
            }
        }

        // ---- main chart + swap column ------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gridSpacing

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.gridSpacing

                Panel {
                    Layout.fillWidth: true
                    Layout.minimumHeight: 260
                    title: qsTr("RAM usage")
                    iconSource: "office-chart-bar"
                    tint: Theme.memColor
                    LineChartItem {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 190
                        series: Monitor.mem.usageHistory
                        lineColor: Theme.memColor
                        areaColor: Qt.alpha(Theme.memColor, 0.25)
                        showGrid: true
                        lineWidth: 2
                        maxValue: 100
                        axisUnit: " %"
                        windowSeconds: Monitor.historySeconds
                    }
                }

                Panel {
                    Layout.fillWidth: true
                    title: qsTr("Memory composition (%1)").arg(App.fmtBytes(Monitor.mem.total))
                    iconSource: "drive-multidisk"
                    tint: Theme.memColor
                    Row {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 22
                        Layout.topMargin: 4
                        spacing: 2
                        Repeater {
                            model: [
                                { v: Monitor.mem.used, c: Theme.memColor },
                                { v: Monitor.mem.buffers, c: Qt.alpha(Theme.memColor, 0.70) },
                                { v: Monitor.mem.cached, c: Qt.alpha(Theme.memColor, 0.45) },
                                { v: Monitor.mem.available, c: Qt.alpha(Theme.memColor, 0.20) }
                            ]
                            delegate: Rectangle {
                                required property var modelData
                                width: parent.width * Math.max(modelData.v, 0) / root.compTotal
                                height: parent.height
                                radius: 4
                                color: modelData.c
                            }
                        }
                    }
                    GridLayout {
                        Layout.fillWidth: true
                        columns: 4
                        columnSpacing: 10
                        Repeater {
                            model: [
                                { l: qsTr("Used"), v: Monitor.mem.used, c: Theme.memColor },
                                { l: qsTr("Buffers"), v: Monitor.mem.buffers, c: Qt.alpha(Theme.memColor, 0.70) },
                                { l: qsTr("Cache"), v: Monitor.mem.cached, c: Qt.alpha(Theme.memColor, 0.45) },
                                { l: qsTr("Available"), v: Monitor.mem.available, c: Qt.alpha(Theme.memColor, 0.20) }
                            ]
                            delegate: ColumnLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 2
                                RowLayout {
                                    spacing: 6
                                    Rectangle { width: 10; height: 10; radius: 3; color: modelData.c }
                                    Text { text: modelData.l; font.pixelSize: 11; font.bold: true; color: Theme.text; elide: Text.ElideRight }
                                }
                                Text {
                                    text: "%1 (%2 %)".arg(App.fmtBytes(modelData.v))
                                          .arg(App.fmtNum(100 * modelData.v / root.compTotal, 0))
                                    font.pixelSize: 11
                                    color: Theme.subtext
                                }
                            }
                        }
                    }
                }
            }

            Column {
                Layout.preferredWidth: Math.min(root.width * 0.34, 520)
                Layout.minimumWidth: 280
                spacing: Theme.gridSpacing

                Panel {
                    width: parent.width
                    height: Math.max(implicitHeight, 230)
                    title: qsTr("Swap memory (SWAP / ZRAM)")
                    iconSource: "document-swap"
                    tint: Theme.swapColor
                    Text {
                        text: Monitor.mem.swapTotal > 0
                            ? "%1 / %2".arg(App.fmtBytes(Monitor.mem.swapUsed)).arg(App.fmtBytes(Monitor.mem.swapTotal))
                            : qsTr("disabled")
                        font: Qt.font({ pixelSize: 20, weight: Font.DemiBold })
                        color: Theme.swapColor
                    }
                    LineChartItem {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 110
                        series: Monitor.mem.swapHistory
                        lineColor: Theme.swapColor
                        areaColor: Qt.alpha(Theme.swapColor, 0.25)
                        showGrid: true
                        lineWidth: 2
                        maxValue: 100
                        axisUnit: " %"
                        windowSeconds: Monitor.historySeconds
                    }
                    KVRow { label: qsTr("Load"); value: Monitor.mem.swapTotal > 0 ? App.fmtNum(Monitor.mem.swapPercent, 0) + " %" : "—" }
                    KVRow { label: qsTr("ZRAM used"); value: Monitor.mem.zramTotal > 0 ? "%1 / %2".arg(App.fmtBytes(Monitor.mem.zramUsed)).arg(App.fmtBytes(Monitor.mem.zramTotal)) : qsTr("none") }
                }

                Panel {
                    width: parent.width
                    height: implicitHeight
                    title: qsTr("Memory information")
                    iconSource: "help-about"
                    tint: Theme.memColor
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 7
                        KVRow { label: qsTr("Memory type"); value: "—" }
                        KVRow { label: qsTr("Speed"); value: "—" }
                        KVRow { label: qsTr("Socket count"); value: "—" }
                        KVRow { label: qsTr("Installed"); value: App.fmtBytes(Monitor.mem.total) }
                        KVRow { label: qsTr("Available to system"); value: App.fmtBytes(Monitor.mem.available) }
                        KVRow { label: qsTr("Shared"); value: App.fmtBytes(Monitor.mem.shared) }
                        KVRow { label: qsTr("Swap file"); value: Monitor.mem.swapTotal > 0 ? App.fmtBytes(Monitor.mem.swapTotal) : qsTr("none") }
                    }
                }
            }
        }
    }
}

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// Dashboard (design 2.0): four summary cards + a grid of clickable resource cards.
Flickable {
    id: root
    contentHeight: col.height + 2 * Theme.pageMargin
    boundsBehavior: Flickable.DragOverBounds
    clip: true
    signal navigate(int page)

    readonly property var ethIf: Monitor.net.interfaces.filter(i => !i.wifi && i.up)[0] || null
    readonly property var wifiIf: Monitor.net.interfaces.filter(i => i.wifi)[0] || null
    readonly property var wifiHist: root.wifiIf ? (Monitor.net.interfaceHistory[root.wifiIf.name] || null) : null

    ColumnLayout {
        id: col
        x: Theme.pageMargin
        y: Theme.pageMargin
        width: root.width - 2 * Theme.pageMargin
        spacing: Theme.gridSpacing

        PageHeader {
            title: qsTr("Dashboard")
            subtitle: "%1 · %2".arg(App.hostname()).arg(App.prettyName())
            actionsData: [refreshCombo, searchField]
        }

        // ---- four compact summary cards -------------------------------------
        GridLayout {
            Layout.fillWidth: true
            columns: root.width > 1100 ? 4 : root.width > 620 ? 2 : 1
            rowSpacing: Theme.gridSpacing
            columnSpacing: Theme.gridSpacing

            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: "CPU"
                iconSource: "cpu"
                tint: Theme.cpuColor
                valueText: Monitor.cpu.usage < 0 ? "—" : App.fmtNum(Monitor.cpu.usage, 0) + " %"
                series: Monitor.cpu.usageHistory
                chartMax: 100
                onClicked: root.navigate(3)
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: qsTr("RAM")
                iconSource: "memory"
                tint: Theme.memColor
                valueText: App.fmtNum(Monitor.mem.usagePercent, 0) + " %"
                series: Monitor.mem.usageHistory
                chartMax: 100
                onClicked: root.navigate(4)
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: "GPU"
                iconSource: "video-x-generic"
                tint: Theme.gpuColor
                valueText: Monitor.gpu.utilization < 0 ? "—" : App.fmtNum(Monitor.gpu.utilization, 0) + " %"
                series: Monitor.gpu.utilHistory
                chartMax: 100
                onClicked: root.navigate(6)
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: "Ethernet"
                iconSource: "network-wired"
                tint: Theme.ethColor
                valueText: App.fmtRate(Monitor.net.rxRate)
                subText: "↑ " + App.fmtRate(Monitor.net.txRate)
                series: Monitor.net.rxHistory
                onClicked: root.navigate(9)
            }
        }

        SectionTitle { text: qsTr("Component performance") }

        // ---- six large monitoring cards --------------------------------------
        GridLayout {
            Layout.fillWidth: true
            columns: root.width > 1500 ? 3 : root.width > 950 ? 2 : 1
            rowSpacing: Theme.gridSpacing
            columnSpacing: Theme.gridSpacing

            ResourceCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 250
                title: qsTr("Processor")
                iconSource: "cpu"
                tint: Theme.cpuColor
                topRight: qsTr("%1 threads").arg(Monitor.cpu.cores)
                valueText: Monitor.cpu.usage < 0 ? "—" : App.fmtNum(Monitor.cpu.usage, 0) + " %"
                subText: qsTr("avg %1 GHz · load %2").arg(App.fmtNum(Monitor.cpu.freqMhz / 1000, 2))
                    .arg(App.fmtNum(Monitor.cpu.load1, 2))
                series: Monitor.cpu.usageHistory
                chartMax: 100
                axisUnit: " %"
                windowSeconds: Monitor.historySeconds
                onClicked: root.navigate(3)
            }

            ResourceCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 250
                title: qsTr("Memory")
                iconSource: "memory"
                tint: Theme.memColor
                topRight: App.fmtNum(Monitor.mem.usagePercent, 0) + " %"
                valueText: "%1 / %2".arg(App.fmtBytes(Monitor.mem.used)).arg(App.fmtBytes(Monitor.mem.total))
                series: Monitor.mem.usageHistory
                chartMax: 100
                axisUnit: " %"
                windowSeconds: Monitor.historySeconds
                onClicked: root.navigate(4)

                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    spacing: 8
                    Kirigami.Icon { Layout.preferredWidth: 16; Layout.preferredHeight: 16; source: "document-swap"; isMask: true; color: Theme.subtext }
                    Text { text: "SWAP"; font.pixelSize: 11; font.bold: true; color: Theme.subtext }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: Monitor.mem.swapTotal > 0
                            ? qsTr("%1 / %2 (%3 %)").arg(App.fmtBytes(Monitor.mem.swapUsed))
                                  .arg(App.fmtBytes(Monitor.mem.swapTotal))
                                  .arg(App.fmtNum(Monitor.mem.swapPercent, 0))
                            : qsTr("disabled")
                        font.pixelSize: 11
                        color: Theme.text
                    }
                }
                Meter {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 6
                    value: Monitor.mem.swapPercent
                    overrideColor: Theme.swapColor
                }
            }

            ResourceCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 250
                title: qsTr("Graphics card")
                iconSource: "video-x-generic"
                tint: Theme.gpuColor
                subText: Monitor.gpu.devices.length ? Monitor.gpu.devices[0].name : qsTr("no data")
                valueText: Monitor.gpu.utilization < 0 ? "—" : App.fmtNum(Monitor.gpu.utilization, 0) + " %"
                rows: Monitor.gpu.vramTotal > 0 ? [
                    { label: "VRAM", value: "%1 / %2 (%3 %)".arg(App.fmtBytes(Monitor.gpu.vramUsed))
                          .arg(App.fmtBytes(Monitor.gpu.vramTotal))
                          .arg(App.fmtNum(100 * Monitor.gpu.vramUsed / Monitor.gpu.vramTotal, 0)) }
                ] : []
                series: Monitor.gpu.utilHistory
                chartMax: 100
                axisUnit: " %"
                windowSeconds: Monitor.historySeconds
                onClicked: root.navigate(6)
            }

            ResourceCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 250
                title: qsTr("Disks")
                iconSource: "drive-harddisk"
                tint: Theme.diskColor
                valueText: "↓ %1   ↑ %2".arg(App.fmtRate(Monitor.disk.readRate)).arg(App.fmtRate(Monitor.disk.writeRate))
                series: Monitor.disk.readHistory.map(v => v * 1024)
                series2: Monitor.disk.writeHistory.map(v => v * 1024)
                axisBytes: true
                windowSeconds: Monitor.historySeconds
                onClicked: root.navigate(8)

                Repeater {
                    model: Math.min(Monitor.disk.devices.length, 4)
                    delegate: RowLayout {
                        id: dashDiskRow
                        required property int index
                        readonly property var d: Monitor.disk.devices[index]
                        Layout.fillWidth: true
                        Layout.topMargin: 2
                        spacing: 8
                        Text { text: d.name; font.pixelSize: 11; color: Theme.subtext }
                        Meter {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 4
                            value: d.busy
                            overrideColor: Theme.diskColor
                        }
                        Text { text: App.fmtBytes(d.sizeBytes); font.pixelSize: 11; color: Theme.text }
                    }
                }
            }

            ResourceCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 250
                title: "Ethernet"
                iconSource: "network-wired"
                tint: Theme.ethColor
                valueText: "↓ %1   ↑ %2".arg(App.fmtRate(Monitor.net.rxRate)).arg(App.fmtRate(Monitor.net.txRate))
                series: Monitor.net.rxHistory
                series2: Monitor.net.txHistory
                axisBytes: true
                windowSeconds: Monitor.historySeconds
                rows: root.ethIf ? [
                    { label: root.ethIf.name,
                      value: qsTr("Connected · %1").arg(root.ethIf.speedMbps > 0 ? (root.ethIf.speedMbps >= 1000 ? App.fmtNum(root.ethIf.speedMbps / 1000, 0) + " Gbit/s" : root.ethIf.speedMbps + " Mbit/s") : "—") }
                ] : []
                onClicked: root.navigate(9)
            }

            ResourceCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 250
                title: "Wi-Fi"
                iconSource: "network-wireless"
                tint: Theme.wifiColor
                subText: root.wifiIf ? root.wifiIf.name : qsTr("no adapter")
                topRight: root.wifiIf && root.wifiIf.up ? qsTr("• Connected") : ""
                valueText: root.wifiIf
                    ? "↓ %1   ↑ %2".arg(App.fmtRate(root.wifiIf.rxRate)).arg(App.fmtRate(root.wifiIf.txRate))
                    : "—"
                series: root.wifiHist ? root.wifiHist.rx : []
                series2: root.wifiHist ? root.wifiHist.tx : []
                axisBytes: true
                windowSeconds: Monitor.historySeconds
                rows: root.wifiIf && (root.wifiIf.ssid || "") !== "" ? [
                    { label: "SSID", value: root.wifiIf.ssid },
                    { label: qsTr("Signal"), value: root.wifiIf.signalDbm !== undefined
                          ? "%1 dBm (%2 %)".arg(root.wifiIf.signalDbm).arg(root.wifiIf.strength || 0) : "—" }
                ] : []
                onClicked: root.navigate(10)
            }
        }
    }

    // header widgets (re-parented into the PageHeader action row)
    DarkComboBox {
        id: refreshCombo
        Layout.preferredWidth: 96
        model: ["0,5 s", "1 s", "2 s", "5 s"]
        currentIndex: Math.max(0, [500, 1000, 2000, 5000].indexOf(Settings.refreshMs))
        onActivated: Settings.refreshMs = [500, 1000, 2000, 5000][currentIndex]
    }
    QQC.TextField {
        id: searchField
        Layout.preferredWidth: 250
        placeholderText: qsTr("Search processes, services…")
        leftPadding: 34
        onAccepted: { Monitor.processes.filterText = text; root.navigate(1) }
        Kirigami.Icon {
            source: "search"
            x: 10
            y: (searchField.height - height) / 2
            width: 16
            height: 16
            isMask: true
            color: Theme.subtext
        }
    }
}

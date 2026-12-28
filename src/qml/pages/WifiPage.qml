import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// Wi-Fi detail (design 2.0): SSID, signal, traffic — separate from Ethernet.
Flickable {
    id: root
    contentHeight: col.height + 2 * Theme.pageMargin
    boundsBehavior: Flickable.DragOverBounds
    clip: true

    readonly property var wifiIf: Monitor.net.interfaces.filter(i => i.wifi)[0] || null
    readonly property var hist: wifiIf ? (Monitor.net.interfaceHistory[wifiIf.name] || null) : null
    readonly property int freq: wifiIf && wifiIf.freqMhz ? wifiIf.freqMhz : 0
    readonly property string bandText: freq === 0 ? "—"
        : freq <= 2483 ? qsTr("2.4 GHz") : freq <= 2499 ? qsTr("5 GHz") : qsTr("6 GHz")
    readonly property int channel: freq === 0 ? 0
        : freq <= 2483 ? (freq - 2407) / 5 : (freq - 5000) / 5

    ColumnLayout {
        id: col
        x: Theme.pageMargin
        y: Theme.pageMargin
        width: root.width - 2 * Theme.pageMargin
        spacing: Theme.gridSpacing

        PageHeader {
            title: "Wi-Fi"
            subtitle: root.wifiIf
                ? "%1 · %2".arg(root.wifiIf.name).arg(root.wifiIf.up ? qsTr("Connected") : qsTr("Disconnected"))
                : qsTr("no wireless adapter")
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
                title: qsTr("Signal")
                iconSource: "network-wireless"
                tint: Theme.wifiColor
                valueText: root.wifiIf && root.wifiIf.strength !== undefined ? root.wifiIf.strength + " %" : "—"
                series: Monitor.net.signalHistory
                chartMax: 100
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: qsTr("Download")
                iconSource: "arrow-down"
                tint: Theme.wifiColor
                valueText: App.fmtRate(root.wifiIf ? root.wifiIf.rxRate : 0)
                series: root.hist ? root.hist.rx : []
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: qsTr("Upload")
                iconSource: "arrow-up"
                tint: Theme.wifiColor
                valueText: App.fmtRate(root.wifiIf ? root.wifiIf.txRate : 0)
                series: root.hist ? root.hist.tx : []
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: qsTr("Frequency")
                iconSource: "office-chart-line"
                tint: Theme.wifiColor
                valueText: root.freq > 0 ? root.bandText : "—"
                subText: root.channel > 0 ? qsTr("channel %1").arg(root.channel) : ""
            }
        }

        Panel {
            Layout.fillWidth: true
            Layout.minimumHeight: 300
            title: qsTr("Wi-Fi traffic (download and upload)")
            iconSource: "office-chart-bar"
            tint: Theme.wifiColor
            headerData: [legendRow]
            RowLayout {
                id: legendRow
                spacing: 14
                RowLayout {
                    spacing: 5
                    Rectangle { width: 10; height: 10; radius: 5; color: Theme.memColor }
                    Text { text: qsTr("Download"); font.pixelSize: 11; color: Theme.subtext }
                }
                RowLayout {
                    spacing: 5
                    Rectangle { width: 10; height: 10; radius: 5; color: Theme.wifiColor }
                    Text { text: qsTr("Upload"); font.pixelSize: 11; color: Theme.subtext }
                }
            }
            LineChartItem {
                Layout.fillWidth: true
                Layout.preferredHeight: 230
                series: root.hist ? root.hist.rx : []
                series2: root.hist ? root.hist.tx : []
                lineColor: Theme.memColor
                areaColor: Qt.alpha(Theme.memColor, 0.20)
                lineColor2: Theme.wifiColor
                areaColor2: Qt.alpha(Theme.wifiColor, 0.14)
                showGrid: true
                lineWidth: 2
                axisBytes: true
                windowSeconds: Monitor.historySeconds
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gridSpacing

            Panel {
                Layout.fillWidth: true
                Layout.minimumHeight: 260
                title: qsTr("Signal strength")
                iconSource: "network-wireless"
                tint: Theme.wifiColor
                LineChartItem {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 190
                    series: Monitor.net.signalHistory
                    lineColor: Theme.wifiColor
                    areaColor: Qt.alpha(Theme.wifiColor, 0.22)
                    showGrid: true
                    lineWidth: 2
                    maxValue: 100
                    axisUnit: " %"
                    windowSeconds: Monitor.historySeconds
                }
            }

            Panel {
                Layout.fillWidth: true
                Layout.minimumHeight: 260
                title: qsTr("Connection")
                iconSource: "network-connect"
                tint: Theme.wifiColor
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 7
                    KVRow { label: "SSID"; value: root.wifiIf && root.wifiIf.ssid ? root.wifiIf.ssid : "—" }
                    KVRow {
                        label: qsTr("Signal")
                        value: root.wifiIf && root.wifiIf.signalDbm !== undefined && root.wifiIf.signalDbm !== 0
                            ? "%1 dBm (%2 %)".arg(root.wifiIf.signalDbm).arg(root.wifiIf.strength || 0)
                            : root.wifiIf && root.wifiIf.strength !== undefined ? root.wifiIf.strength + " %" : "—"
                    }
                    KVRow { label: qsTr("Frequency"); value: root.freq > 0 ? "%1 (%2 MHz)".arg(root.bandText).arg(root.freq) : "—" }
                    KVRow { label: qsTr("Channel"); value: root.channel > 0 ? String(root.channel) : "—" }
                    KVRow { label: qsTr("IPv4 address"); value: root.wifiIf && root.wifiIf.ip4 ? root.wifiIf.ip4 : "—" }
                    KVRow {
                        label: qsTr("Status")
                        value: root.wifiIf ? (root.wifiIf.up ? qsTr("Connected") : qsTr("Disconnected")) : qsTr("No adapter")
                        valueColor: root.wifiIf && root.wifiIf.up ? Theme.success : Theme.subtext
                    }
                }
            }
        }

        Panel {
            Layout.fillWidth: true
            title: qsTr("Available interfaces")
            iconSource: "drive-multidisk"
            tint: Theme.wifiColor
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: Monitor.net.interfaces.filter(i => i.wifi)
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 10
                        Kirigami.Icon { Layout.preferredWidth: 16; Layout.preferredHeight: 16; source: "network-wireless"; isMask: true; color: Theme.wifiColor }
                        Text { text: modelData.name; font.pixelSize: 12; color: Theme.text; Layout.preferredWidth: 90 }
                        Text { text: "Wi-Fi"; font.pixelSize: 12; color: Theme.subtext; Layout.preferredWidth: 60 }
                        Text {
                            text: modelData.up ? qsTr("Connected") : qsTr("Down")
                            font.pixelSize: 12
                            color: modelData.up ? Theme.success : Theme.subtext
                            Layout.preferredWidth: 100
                        }
                        Text { text: modelData.ssid || "—"; font.pixelSize: 12; color: Theme.text; Layout.fillWidth: true; elide: Text.ElideRight }
                        Text {
                            text: modelData.strength !== undefined ? modelData.strength + " %" : "—"
                            font.pixelSize: 12
                            color: Theme.subtext
                        }
                        Text { text: modelData.ip4 || "—"; font.pixelSize: 12; color: Theme.subtext }
                    }
                }
                Text {
                    visible: Monitor.net.interfaces.filter(i => i.wifi).length === 0
                    text: qsTr("No wireless interfaces on this machine.")
                    font.pixelSize: 12
                    color: Theme.subtext
                }
            }
        }
    }
}

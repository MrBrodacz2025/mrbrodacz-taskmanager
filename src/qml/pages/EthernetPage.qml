import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// Ethernet detail (design 2.0): two independent charts + link facts.
Flickable {
    id: root
    contentHeight: col.height + 2 * Theme.pageMargin
    boundsBehavior: Flickable.DragOverBounds
    clip: true

    readonly property var ethIf: Monitor.net.interfaces.filter(i => !i.wifi)[0] || null
    readonly property var hist: ethIf ? (Monitor.net.interfaceHistory[ethIf.name] || null) : null
    readonly property string linkText: ethIf && ethIf.speedMbps > 0
        ? (ethIf.speedMbps >= 1000 ? App.fmtNum(ethIf.speedMbps / 1000, 0) + " Gbit/s" : ethIf.speedMbps + " Mbit/s")
        : "—"

    ColumnLayout {
        id: col
        x: Theme.pageMargin
        y: Theme.pageMargin
        width: root.width - 2 * Theme.pageMargin
        spacing: Theme.gridSpacing

        PageHeader {
            title: qsTr("Ethernet")
            subtitle: root.ethIf
                ? "%1 · %2".arg(root.ethIf.name).arg(root.ethIf.up ? qsTr("Connected") : qsTr("Disconnected"))
                : qsTr("no wired adapter")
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
                title: qsTr("Download")
                iconSource: "arrow-down"
                tint: Theme.ethColor
                valueText: App.fmtRate(root.ethIf ? root.ethIf.rxRate : 0)
                progress: root.ethIf && root.ethIf.speedMbps > 0
                    ? Math.min(100, root.ethIf.rxRate * 8 / (root.ethIf.speedMbps * 1e6) * 100) : 0
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: qsTr("Upload")
                iconSource: "arrow-up"
                tint: Theme.ethColor
                valueText: App.fmtRate(root.ethIf ? root.ethIf.txRate : 0)
                progress: root.ethIf && root.ethIf.speedMbps > 0
                    ? Math.min(100, root.ethIf.txRate * 8 / (root.ethIf.speedMbps * 1e6) * 100) : 0
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: qsTr("Link")
                iconSource: "network-connect"
                tint: Theme.ethColor
                valueText: root.linkText
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 116
                title: qsTr("Status")
                iconSource: "dialog-ok"
                tint: root.ethIf && root.ethIf.up ? Theme.success : Theme.subtext
                valueText: root.ethIf ? (root.ethIf.up ? qsTr("Connected") : qsTr("Down")) : "—"
            }
        }

        // ---- two independent charts (goal §5) ----------------------------------
        GridLayout {
            Layout.fillWidth: true
            columns: root.width > 1200 ? 2 : 1
            rowSpacing: Theme.gridSpacing
            columnSpacing: Theme.gridSpacing

            Panel {
                Layout.fillWidth: true
                Layout.minimumHeight: 280
                title: qsTr("Download traffic")
                iconSource: "arrow-down"
                tint: Theme.ethColor
                LineChartItem {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 210
                    series: root.hist ? root.hist.rx : Monitor.net.rxHistory
                    lineColor: Theme.ethColor
                    areaColor: Qt.alpha(Theme.ethColor, 0.22)
                    showGrid: true
                    lineWidth: 2
                    axisBytes: true
                    windowSeconds: Monitor.historySeconds
                }
            }
            Panel {
                Layout.fillWidth: true
                Layout.minimumHeight: 280
                title: qsTr("Upload traffic")
                iconSource: "arrow-up"
                tint: Theme.ethColor
                LineChartItem {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 210
                    series: root.hist ? root.hist.tx : Monitor.net.txHistory
                    lineColor: Qt.alpha(Theme.ethColor, 0.65)
                    areaColor: Qt.alpha(Theme.ethColor, 0.14)
                    showGrid: true
                    lineWidth: 2
                    axisBytes: true
                    windowSeconds: Monitor.historySeconds
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gridSpacing

            Panel {
                Layout.fillWidth: true
                title: qsTr("Interface information")
                iconSource: "help-about"
                tint: Theme.ethColor
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 7
                    KVRow { label: qsTr("Interface name"); value: root.ethIf ? root.ethIf.name : "—" }
                    KVRow { label: qsTr("Link speed"); value: root.linkText }
                    KVRow { label: qsTr("State"); value: root.ethIf ? root.ethIf.state : "—" }
                    KVRow { label: qsTr("IPv4 address"); value: root.ethIf && root.ethIf.ip4 ? root.ethIf.ip4 : "—" }
                }
            }

            Panel {
                Layout.fillWidth: true
                title: qsTr("Data transfer")
                iconSource: "network-workgroup"
                tint: Theme.ethColor
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 7
                    KVRow { label: qsTr("Total received"); value: root.ethIf ? App.fmtBytes(root.ethIf.rxTotal) : "—" }
                    KVRow { label: qsTr("Total sent"); value: root.ethIf ? App.fmtBytes(root.ethIf.txTotal) : "—" }
                }
            }
        }
    }
}

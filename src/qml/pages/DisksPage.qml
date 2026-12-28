import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// Disks detail (design 2.0): selectable disk list + per-disk charts and facts.
Flickable {
    id: root
    contentHeight: col.height + 2 * Theme.pageMargin
    boundsBehavior: Flickable.DragOverBounds
    clip: true

    property int selectedIdx: 0
    readonly property var devs: Monitor.disk.devices
    readonly property int devCount: devs.length
    readonly property var sel: devs.length > 0 ? devs[Math.min(selectedIdx, devs.length - 1)] : null
    readonly property var selHist: sel ? (Monitor.disk.deviceHistory[sel.name] || null) : null
    readonly property real selUsed: sel ? (sel.usedBytes || 0) : 0
    readonly property real selPct: sel && sel.sizeBytes > 0 ? 100 * selUsed / sel.sizeBytes : -1

    ColumnLayout {
        id: col
        x: Theme.pageMargin
        y: Theme.pageMargin
        width: root.width - 2 * Theme.pageMargin
        spacing: Theme.gridSpacing

        PageHeader {
            title: qsTr("Disks")
            subtitle: qsTr("%1 physical devices").arg(root.devs.length)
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
                title: qsTr("Read")
                iconSource: "arrow-down"
                tint: Theme.diskColor
                valueText: App.fmtRate(Monitor.disk.readRate)
                progress: Math.min(100, Monitor.disk.readRate / (500 * 1024 * 1024) * 100)
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 110
                title: qsTr("Write")
                iconSource: "arrow-up"
                tint: Theme.diskColor
                valueText: App.fmtRate(Monitor.disk.writeRate)
                progress: Math.min(100, Monitor.disk.writeRate / (500 * 1024 * 1024) * 100)
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 110
                title: qsTr("Activity")
                iconSource: "speedometer"
                tint: Theme.diskColor
                valueText: App.fmtNum(Monitor.disk.busyPercent, 0) + " %"
                progress: Monitor.disk.busyPercent
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 110
                title: qsTr("Disks")
                iconSource: "drive-harddisk"
                tint: Theme.text
                valueText: String(root.devs.length)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gridSpacing

            // ---- disk picker ----------------------------------------------------
            Panel {
                Layout.preferredWidth: Math.min(root.width * 0.26, 340)
                Layout.minimumWidth: 250
                Layout.minimumHeight: 380
                title: qsTr("Disks (%1)").arg(root.devs.length)
                iconSource: "drive-harddisk"
                tint: Theme.diskColor
                Repeater {
                    // Count model, not the device list: a list model is a fresh array
                    // every 1 s tick, so the Repeater destroyed and rebuilt all rows and
                    // restarted their entry animations. Capacity percentages are static,
                    // yet the bars pulsed from empty once per second.
                    model: root.devCount
                    delegate: Rectangle {
                        id: diskRow
                        required property int index
                        readonly property var d: index < root.devs.length ? root.devs[index] : null
                        visible: d !== null
                        Layout.fillWidth: true
                        Layout.preferredHeight: 64
                        radius: Theme.radiusSmall
                        color: root.selectedIdx === index ? Qt.alpha(Theme.diskColor, 0.10) : "transparent"
                        border.width: 1
                        border.color: root.selectedIdx === index ? Theme.diskColor : Theme.outline
                        Behavior on color { ColorAnimation { duration: Theme.animMs } }
                        Behavior on border.color { ColorAnimation { duration: Theme.animMs } }
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 3
                            RowLayout {
                                spacing: 8
                                Layout.fillWidth: true
                                Kirigami.Icon { Layout.preferredWidth: 16; Layout.preferredHeight: 16; source: "drive-harddisk"; isMask: true; color: Theme.subtext }
                                Text { text: diskRow.d.name; font.pixelSize: 12; font.bold: true; color: Theme.text }
                                Item { Layout.fillWidth: true }
                                Text {
                                    text: "%1 · %2".arg(App.fmtBytes(diskRow.d.sizeBytes)).arg(diskRow.d.type)
                                    font.pixelSize: 11
                                    color: Theme.subtext
                                }
                            }
                            RowLayout {
                                spacing: 8
                                Layout.fillWidth: true
                                Meter {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 5
                                    value: diskRow.d.sizeBytes > 0 && diskRow.d.usedBytes !== undefined
                                        ? 100 * diskRow.d.usedBytes / diskRow.d.sizeBytes : 0
                                    overrideColor: Theme.diskColor
                                    autoColor: false
                                }
                                Text {
                                    text: diskRow.d.sizeBytes > 0 && diskRow.d.usedBytes !== undefined
                                        ? App.fmtNum(100 * diskRow.d.usedBytes / diskRow.d.sizeBytes, 0) + " %" : "—"
                                    font.pixelSize: 11
                                    color: Theme.subtext
                                }
                            }
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.selectedIdx = index
                        }
                    }
                }
            }

            // ---- selected disk ---------------------------------------------------
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.gridSpacing
                visible: root.sel !== null

                Panel {
                    Layout.fillWidth: true
                    Layout.minimumHeight: 300
                    title: root.sel ? "%1 · %2".arg(root.sel.name).arg(qsTr("Read / write (last %1 s)").arg(Monitor.historySeconds)) : ""
                    iconSource: "office-chart-bar"
                    tint: Theme.diskColor
                    headerData: [selBadge]
                    Text {
                        id: selBadge
                        visible: root.sel !== null
                        text: root.sel
                            ? "%1 · %2 · %3".arg(root.sel.type)
                                  .arg(App.fmtBytes(root.sel.sizeBytes))
                                  .arg(root.selPct >= 0 ? qsTr("used %1 %").arg(App.fmtNum(root.selPct, 0)) : "")
                            : ""
                        font.pixelSize: 11
                        color: Theme.subtext
                    }
                    LineChartItem {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 220
                        series: root.selHist ? root.selHist.r : []
                        series2: root.selHist ? root.selHist.w : []
                        lineColor: Theme.diskColor
                        areaColor: Qt.alpha(Theme.diskColor, 0.22)
                        lineColor2: Qt.alpha(Theme.diskColor, 0.55)
                        areaColor2: Qt.alpha(Theme.diskColor, 0.08)
                        showGrid: true
                        lineWidth: 2
                        axisBytes: true
                        windowSeconds: Monitor.historySeconds
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: root.width > 1200 ? 3 : 2
                    rowSpacing: Theme.gridSpacing
                    columnSpacing: Theme.gridSpacing

                    Panel {
                        Layout.fillWidth: true
                        title: qsTr("Capacity")
                        iconSource: "drive-multidisk"
                        tint: Theme.diskColor
                        visible: root.sel !== null
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 7
                            KVRow { label: qsTr("Total"); value: root.sel ? App.fmtBytes(root.sel.sizeBytes) : "—" }
                            KVRow { label: qsTr("Used"); value: root.sel && root.sel.usedBytes !== undefined ? App.fmtBytes(root.selUsed) : "—" }
                            KVRow { label: qsTr("Free"); value: root.sel && root.sel.usedBytes !== undefined ? App.fmtBytes(Math.max(root.sel.sizeBytes - root.selUsed, 0)) : "—" }
                            KVRow { label: qsTr("Usage"); value: root.selPct >= 0 ? App.fmtNum(root.selPct, 0) + " %" : "—"; valueColor: Theme.diskColor }
                            Meter { Layout.fillWidth: true; Layout.preferredHeight: 6; value: Math.max(root.selPct, 0); overrideColor: Theme.diskColor; autoColor: false }
                        }
                    }

                    Panel {
                        Layout.fillWidth: true
                        title: qsTr("Temperature")
                        iconSource: "speedometer"
                        tint: Theme.diskColor
                        visible: root.sel !== null
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 7
                            KVRow {
                                label: qsTr("Current")
                                value: root.sel && root.sel.tempC !== undefined ? App.fmtTemp(root.sel.tempC) : "—"
                                valueColor: root.sel && root.sel.tempC !== undefined ? Theme.tempColor(root.sel.tempC) : Theme.text
                            }
                            KVRow { label: qsTr("Minimum"); value: "—" }
                            KVRow { label: qsTr("Maximum"); value: "—" }
                            KVRow { label: qsTr("Read rate"); value: root.sel ? App.fmtRate(root.sel.readRate) : "—" }
                            KVRow { label: qsTr("Write rate"); value: root.sel ? App.fmtRate(root.sel.writeRate) : "—" }
                            KVRow { label: qsTr("Busy"); value: root.sel ? App.fmtNum(root.sel.busy, 0) + " %" : "—" }
                        }
                    }

                    Panel {
                        Layout.fillWidth: true
                        title: qsTr("SMART status")
                        iconSource: "checkmark"
                        tint: Theme.diskColor
                        visible: root.sel !== null
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 7
                            KVRow { label: qsTr("State"); value: "—" }
                            KVRow { label: qsTr("Error count"); value: "—" }
                            KVRow { label: qsTr("Reallocated sectors"); value: "—" }
                            KVRow { label: qsTr("Power-on hours"); value: "—" }
                            Text {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                text: qsTr("SMART attributes require elevated privileges (smartctl), so they are not shown here.")
                                font.pixelSize: 10
                                color: Theme.subtext
                            }
                        }
                    }
                }

                Panel {
                    Layout.fillWidth: true
                    title: qsTr("Mount points")
                    iconSource: "folder"
                    tint: Theme.diskColor
                    visible: root.sel !== null
                    Text {
                        Layout.fillWidth: true
                        text: root.sel && (root.sel.mounts || []).length
                            ? root.sel.mounts.join("   ")
                            : qsTr("no mounted filesystems on this device")
                        font.pixelSize: 12
                        color: root.sel && (root.sel.mounts || []).length ? Theme.text : Theme.subtext
                    }
                }
            }

            Panel {
                Layout.fillWidth: true
                visible: root.sel === null
                title: qsTr("No disks found")
                iconSource: "dialog-warning"
                tint: Theme.warning
                Text { text: qsTr("This system exposes no physical block devices."); font.pixelSize: 12; color: Theme.subtext }
            }
        }
    }
}

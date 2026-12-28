import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// Hardware inventory built only from readable sources (/proc, /sys, DMI).
// Values that need root or are simply absent are hidden or shown as "—".
Flickable {
    id: root

    readonly property string cpuName: App.cpuBrand()
    readonly property bool cpuTempOk: Monitor.sensors.cpuTemp >= 0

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
            title: qsTr("Hardware")
            subtitle: "%1 · %2".arg(App.hostname()).arg(App.prettyName())
            actionsData: [sourceBadge]
        }

        Badge {
            id: sourceBadge
            text: qsTr("from /proc and /sys")
            tint: Theme.subtext
        }

        // =================== CPU =============================================
        SectionTitle { text: qsTr("Processor") }

        GridLayout {
            Layout.fillWidth: true
            columns: root.width > 1400 ? 4 : root.width > 1000 ? 3 : 2
            rowSpacing: Theme.gridSpacing
            columnSpacing: Theme.gridSpacing

            StatCard {
                Layout.fillWidth: true
                Layout.columnSpan: root.width > 1000 ? 2 : 1
                title: qsTr("Model")
                iconSource: "cpu"
                valueText: ""
                subText: root.cpuName.length > 0 ? root.cpuName : "—"
                contentData: [cpuBrandRow]

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    id: cpuBrandRow
                    Text {
                        text: root.cpuName.length > 0 ? root.cpuName : qsTr("model name not readable")
                        font.pixelSize: 13
                        color: Theme.text
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                    }
                    Badge {
                        visible: root.cpuTempOk
                        text: App.fmtTemp(Monitor.sensors.cpuTemp)
                        tint: Theme.tempColor(Monitor.sensors.cpuTemp)
                    }
                }
            }

            StatCard {
                Layout.fillWidth: true
                title: qsTr("Threads")
                valueText: String(Monitor.cpu.cores)
                subText: Monitor.cpu.perCore.length > 0
                    ? qsTr("%1 per-core samples").arg(Monitor.cpu.perCore.length) : ""
            }

            StatCard {
                Layout.fillWidth: true
                title: qsTr("Clock")
                valueText: Monitor.cpu.freqMhz > 0
                    ? Math.round(Monitor.cpu.freqMhz) + " MHz" : "—"
                subText: Monitor.cpu.maxFreqMhz > 0
                    ? qsTr("boost %1 MHz").arg(Math.round(Monitor.cpu.maxFreqMhz))
                    : qsTr("boost ceiling not reported")
            }

            StatCard {
                Layout.fillWidth: true
                title: qsTr("Load average")
                valueText: App.fmtNum(Monitor.cpu.load1, 2)
                contentData: [hwLoadRows]

                ColumnLayout {
                    id: hwLoadRows
                    Layout.fillWidth: true
                    spacing: 4
                    Repeater {
                        model: [
                            { k: qsTr("1 minute"), v: App.fmtNum(Monitor.cpu.load1, 2) },
                            { k: qsTr("5 minutes"), v: App.fmtNum(Monitor.cpu.load5, 2) },
                            { k: qsTr("15 minutes"), v: App.fmtNum(Monitor.cpu.load15, 2) }
                        ]
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            Text {
                                text: modelData.k
                                font.pixelSize: 11
                                color: Theme.subtext
                                Layout.fillWidth: true
                            }
                            Text {
                                text: String(modelData.v)
                                font.family: "monospace"
                                font.pixelSize: 11
                                color: Theme.text
                            }
                        }
                    }
                }
            }

            StatCard {
                Layout.fillWidth: true
                title: qsTr("Package power")
                valueText: Monitor.sensors.powerWatts > 0
                    ? App.fmtNum(Monitor.sensors.powerWatts, 1) + " W" : "—"
                subText: Monitor.sensors.powerWatts > 0
                    ? qsTr("RAPL / hwmon reading") : qsTr("no power interface exposed")
            }
        }

        // =================== GPU =============================================
        SectionTitle { text: qsTr("Graphics") }

        Repeater {
            // Count model: the device list is a new array on every 1 s tick, and a
            // list model makes Repeater destroy and rebuild each card, restarting all
            // of its entry animations. Indexing the property keeps the cards alive.
            model: Monitor.gpu.devices.length
            delegate: Rectangle {
                id: gpuCard
                required property int index
                property var d: Monitor.gpu.devices[index]
                visible: d !== undefined

                Layout.fillWidth: true
                implicitHeight: gpuCardCol.implicitHeight + 32
                radius: Theme.radius
                color: Theme.card
                border.width: 1
                border.color: Theme.outline

                ColumnLayout {
                    id: gpuCardCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 16
                    spacing: 10

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Kirigami.Icon {
                            Layout.preferredWidth: 20
                            Layout.preferredHeight: 20
                            source: "video-x-generic"
                            fallback: "cpu"
                            isMask: true
                            color: Theme.accent
                        }
                        Text {
                            text: gpuCard.d.name && String(gpuCard.d.name).length > 0
                                ? String(gpuCard.d.name) : qsTr("Unknown device")
                            font: Qt.font({ family: Kirigami.Theme.defaultFont.family,
                                            pixelSize: 16, weight: Font.Medium })
                            color: Theme.text
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Badge {
                            visible: gpuCard.d.vendor !== undefined && String(gpuCard.d.vendor).length > 0
                            text: String(gpuCard.d.vendor).toUpperCase()
                            tint: String(gpuCard.d.vendor) === "NVIDIA" ? Theme.success
                                : String(gpuCard.d.vendor) === "AMD" ? Theme.danger : Theme.accent
                        }
                        Badge {
                            visible: gpuCard.d.backend !== undefined && String(gpuCard.d.backend).length > 0
                            text: String(gpuCard.d.backend)
                            tint: Theme.subtext
                        }
                    }

                    Text {
                        visible: gpuCard.d.pciSlot !== undefined && String(gpuCard.d.pciSlot).length > 0
                        text: String(gpuCard.d.pciSlot)
                        font.family: "monospace"
                        font.pixelSize: 10
                        color: Theme.subtext
                    }

                    Repeater {
                        model: [
                            { k: qsTr("Driver"), v: gpuCard.d.driver && String(gpuCard.d.driver).length > 0
                                  ? String(gpuCard.d.driver) : "—" },
                            { k: qsTr("Temperature"), v: gpuCard.d.temperature !== undefined
                                  ? App.fmtTemp(Number(gpuCard.d.temperature)) : "—" },
                            { k: qsTr("Utilization"), v: gpuCard.d.utilization !== undefined
                                  && Number(gpuCard.d.utilization) >= 0
                                  ? App.fmtNum(Number(gpuCard.d.utilization), 0) + " %" : "—" },
                            { k: qsTr("Core clock"), v: gpuCard.d.gpuClock !== undefined
                                  && Number(gpuCard.d.gpuClock) > 0
                                  ? Math.round(Number(gpuCard.d.gpuClock)) + " MHz" : "—" },
                            { k: qsTr("Memory clock"), v: gpuCard.d.memClock !== undefined
                                  && Number(gpuCard.d.memClock) > 0
                                  ? Math.round(Number(gpuCard.d.memClock)) + " MHz" : "—" },
                            { k: qsTr("Peak clock"), v: gpuCard.d.maxClock !== undefined
                                  && Number(gpuCard.d.maxClock) > 0
                                  ? Math.round(Number(gpuCard.d.maxClock)) + " MHz" : "" },
                            { k: qsTr("VRAM"), v: gpuCard.d.vramTotal !== undefined
                                  && Number(gpuCard.d.vramTotal) > 0
                                  ? qsTr("%1 of %2").arg(App.fmtBytes(Number(gpuCard.d.vramUsed)))
                                        .arg(App.fmtBytes(Number(gpuCard.d.vramTotal))) : "—" },
                            { k: qsTr("Power"), v: gpuCard.d.powerWatts !== undefined
                                  && Number(gpuCard.d.powerWatts) >= 0
                                  ? qsTr("%1 W%2").arg(App.fmtNum(Number(gpuCard.d.powerWatts), 1))
                                        .arg(Number(gpuCard.d.powerLimit) > 0
                                            ? " / " + App.fmtNum(Number(gpuCard.d.powerLimit), 0) + " W max" : "")
                                  : "—" },
                            { k: qsTr("Fan"), v: gpuCard.d.fanPercent !== undefined
                                  && Number(gpuCard.d.fanPercent) >= 0
                                  ? Math.round(Number(gpuCard.d.fanPercent)) + " %" : "—" }
                        ].filter(o => String(o.v).length > 0)
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            Text {
                                text: modelData.k
                                font.pixelSize: 12
                                color: Theme.subtext
                                Layout.preferredWidth: 130
                            }
                            Text {
                                text: String(modelData.v)
                                font.family: "monospace"
                                font.pixelSize: 12
                                color: Theme.text
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }

        StatCard {
            Layout.fillWidth: true
            visible: !Monitor.gpu.hasGpu
            title: qsTr("Graphics")
            iconSource: "video-x-generic"
            valueText: qsTr("No GPU device enumerated")
            subText: qsTr("No card was found through NVML, /sys/class/drm or hwmon.")
        }

        Rectangle {
            Layout.fillWidth: true
            visible: Monitor.gpu.nvmlFailed && Monitor.gpu.nvmlError.length > 0
            implicitHeight: nvmlErrCol.implicitHeight + 28
            radius: Theme.radius
            color: Qt.alpha(Theme.warning, 0.10)
            border.width: 1
            border.color: Qt.alpha(Theme.warning, 0.45)

            ColumnLayout {
                id: nvmlErrCol
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 14
                spacing: 6
                Text {
                    text: qsTr("NVML error (reported verbatim)")
                    font.pixelSize: 12
                    font.bold: true
                    color: Theme.warning
                }
                Text {
                    text: Monitor.gpu.nvmlError
                    font.family: "monospace"
                    font.pixelSize: 12
                    color: Theme.text
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                }
            }
        }

        // =================== MEMORY =========================================
        SectionTitle { text: qsTr("Memory") }

        GridLayout {
            Layout.fillWidth: true
            columns: root.width > 1400 ? 4 : root.width > 1000 ? 3 : 2
            rowSpacing: Theme.gridSpacing
            columnSpacing: Theme.gridSpacing

            StatCard {
                Layout.fillWidth: true
                title: qsTr("Installed total")
                iconSource: "memory"
                valueText: App.fmtBytes(Monitor.mem.total)
                subText: qsTr("from /proc/meminfo")
            }
            StatCard {
                Layout.fillWidth: true
                title: qsTr("Used")
                valueText: App.fmtBytes(Monitor.mem.used)
                valueColor: Theme.usageColor(Monitor.mem.usagePercent)
                contentData: [memHwMeter]

                Meter {
                    id: memHwMeter
                    Layout.fillWidth: true
                    value: Monitor.mem.usagePercent
                }
            }
            StatCard {
                Layout.fillWidth: true
                title: qsTr("Available")
                valueText: App.fmtBytes(Monitor.mem.available)
            }
            StatCard {
                Layout.fillWidth: true
                title: qsTr("Cached")
                valueText: App.fmtBytes(Monitor.mem.cached)
                subText: Monitor.mem.swapTotal > 0
                    ? qsTr("swap %1 of %2").arg(App.fmtBytes(Monitor.mem.swapUsed))
                          .arg(App.fmtBytes(Monitor.mem.swapTotal))
                    : qsTr("swap disabled")
            }
        }

        Text {
            Layout.fillWidth: true
            text: qsTr("Module-level details (DIMM SPD) require root and are intentionally not faked.")
            font.pixelSize: 11
            color: Theme.subtext
            wrapMode: Text.WordWrap
        }

        // =================== STORAGE ========================================
        SectionTitle { text: qsTr("Storage") }

        Repeater {
            model: Monitor.disk.devices.length
            delegate: Rectangle {
                id: diskCard
                required property int index
                property var d: Monitor.disk.devices[index]
                visible: d !== undefined
                property var mountList: d && d.mounts !== undefined ? d.mounts : []

                Layout.fillWidth: true
                implicitHeight: diskCardCol.implicitHeight + 32
                radius: Theme.radius
                color: Theme.card
                border.width: 1
                border.color: Theme.outline

                ColumnLayout {
                    id: diskCardCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 16
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Kirigami.Icon {
                            Layout.preferredWidth: 20
                            Layout.preferredHeight: 20
                            source: "drive-harddisk"
                            fallback: "drive-harddisk"
                            isMask: true
                            color: Theme.accent
                        }
                        Text {
                            text: diskCard.d.model && String(diskCard.d.model).length > 0
                                ? String(diskCard.d.model) : String(diskCard.d.name || "")
                            font.pixelSize: 14
                            font.bold: true
                            color: Theme.text
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Text {
                            text: String(diskCard.d.name || "")
                            font.family: "monospace"
                            font.pixelSize: 11
                            color: Theme.subtext
                        }
                        Badge {
                            text: String(diskCard.d.type) === "NVMe" ? qsTr("NVMe")
                                : String(diskCard.d.type) === "MMC" ? qsTr("MMC")
                                : diskCard.d.rotational ? qsTr("HDD") : qsTr("SSD")
                            tint: diskCard.d.rotational ? Theme.warning : Theme.success
                        }
                        Text {
                            text: App.fmtBytes(Number(diskCard.d.sizeBytes))
                            font.family: "monospace"
                            font.pixelSize: 11
                            color: Theme.subtext
                        }
                    }

                    Text {
                        visible: diskCard.mountList.length > 0
                        text: qsTr("Mounts: %1").arg(diskCard.mountList.join(", "))
                        font.family: "monospace"
                        font.pixelSize: 11
                        color: Theme.subtext
                        Layout.fillWidth: true
                        elide: Text.ElideMiddle
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Text {
                            text: qsTr("busy")
                            font.pixelSize: 11
                            color: Theme.subtext
                        }
                        Meter {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 6
                            value: Number(diskCard.d.busy)
                        }
                        Text {
                            text: App.fmtNum(Number(diskCard.d.busy), 0) + " %"
                            font.family: "monospace"
                            font.pixelSize: 11
                            color: Theme.text
                        }
                        Text {
                            text: "↓ " + App.fmtRate(Number(diskCard.d.readRate))
                            font.family: "monospace"
                            font.pixelSize: 11
                            color: Theme.subtext
                        }
                        Text {
                            text: "↑ " + App.fmtRate(Number(diskCard.d.writeRate))
                            font.family: "monospace"
                            font.pixelSize: 11
                            color: Theme.subtext
                        }
                    }
                }
            }
        }

        Text {
            visible: Monitor.disk.devices.length === 0
            text: qsTr("No physical block devices were readable.")
            font.pixelSize: 12
            color: Theme.subtext
        }

        Text {
            Layout.fillWidth: true
            text: qsTr("SMART health is not shown: smartctl would need root and its own daemon, so it is left out rather than guessed.")
            font.pixelSize: 11
            color: Theme.subtext
            wrapMode: Text.WordWrap
        }

        // =================== TEMPERATURES & FANS (SensorTable, mockup 02) ======
        SectionTitle { text: qsTr("Temperatures & fans") }

        // SensorTable renders the DataTable with value/min/max, the fan rows,
        // the §4 fallbacks (rows 8, 14, 15) and the CPU temp history chart.
        // It reads Monitor.sensors directly — no proxy model needed.
        SensorTable {
            Layout.fillWidth: true
        }

        // =================== BOARD / SYSTEM =================================
        SectionTitle { text: qsTr("Motherboard & system") }

        StatCard {
            Layout.fillWidth: true
            title: qsTr("DMI records")
            iconSource: "computer"
            subText: qsTr("Empty entries are hidden; DMI strings may be readable only as root.")
            contentData: [dmiCol]

            ColumnLayout {
                id: dmiCol
                Layout.fillWidth: true
                spacing: 4
                Repeater {
                    model: [
                        { k: qsTr("System vendor"), v: App.dmiField("sys_vendor") },
                        { k: qsTr("Product name"), v: App.dmiField("product_name") },
                        { k: qsTr("Board name"), v: App.dmiField("board_name") },
                        { k: qsTr("BIOS version"), v: App.dmiField("bios_version") },
                        { k: qsTr("Product version"), v: App.dmiField("product_version") }
                    ].filter(o => String(o.v).length > 0)
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        Text {
                            text: modelData.k
                            font.pixelSize: 12
                            color: Theme.subtext
                            Layout.preferredWidth: 150
                        }
                        Text {
                            text: String(modelData.v)
                            font.family: "monospace"
                            font.pixelSize: 12
                            color: Theme.text
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }

        GridLayout {
            Layout.fillWidth: true
            columns: root.width > 1200 ? 4 : root.width > 850 ? 3 : 2
            rowSpacing: Theme.gridSpacing
            columnSpacing: Theme.gridSpacing

            StatCard {
                Layout.fillWidth: true
                title: qsTr("Uptime")
                iconSource: "clock"
                valueText: App.fmtDuration(Monitor.sensors.uptimeSeconds)
            }
            StatCard {
                Layout.fillWidth: true
                title: qsTr("Processes")
                valueText: String(Monitor.processes.count)
                subText: qsTr("sampled this tick")
            }
            StatCard {
                Layout.fillWidth: true
                title: qsTr("Sessions")
                valueText: String(Monitor.users.users.length)
                subText: Monitor.users.currentSeat.length > 0
                    ? qsTr("seat %1").arg(Monitor.users.currentSeat) : ""
            }
            StatCard {
                Layout.fillWidth: true
                title: qsTr("Sampling")
                valueText: Monitor.refreshMs + " ms"
                subText: qsTr("history %1 s").arg(Settings.historySeconds)
            }
        }

        Item { Layout.preferredHeight: Theme.pageMargin }
    }
}

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// Performance hub: one switchable time-series view per sampled resource.
// Everything shown comes from Monitor's ring buffers; missing values render "—".
Flickable {
    id: root

    property string currentSection: "cpu"

    // ---- aggregates over the real history arrays ---------------------------
    readonly property var cpuHist: Monitor.cpu.usageHistory
    readonly property real cpuLast: cpuHist.length > 0 ? Number(cpuHist[cpuHist.length - 1]) : Monitor.cpu.usage
    readonly property real cpuPeak: cpuHist.length > 0
        ? cpuHist.reduce((a, b) => Math.max(Number(a), Number(b)), 0) : Monitor.cpu.usage
    readonly property real cpuMin: cpuHist.length > 0
        ? cpuHist.reduce((a, b) => Math.min(Number(a), Number(b)), 100) : Monitor.cpu.usage

    readonly property var memHist: Monitor.mem.usageHistory
    readonly property real memLast: memHist.length > 0 ? Number(memHist[memHist.length - 1]) : Monitor.mem.usagePercent
    readonly property var swapHist: Monitor.mem.swapHistory
    readonly property real swapLast: swapHist.length > 0 ? Number(swapHist[swapHist.length - 1]) : Monitor.mem.swapPercent
    readonly property var gpuHist: Monitor.gpu.utilHistory
    readonly property var vramHist: Monitor.gpu.vramHistory

    readonly property var wiredIf: Monitor.net.interfaces.filter(i => !i.wifi)
    readonly property var wifiIf: Monitor.net.interfaces.filter(i => i.wifi)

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
            title: qsTr("Performance")
            subtitle: qsTr("Last %1 s").arg(Settings.historySeconds)
            actionsData: [sampleBadge, rangePicker]
        }

        Badge {
            id: sampleBadge
            text: qsTr("%1 ms sample").arg(Monitor.refreshMs)
            tint: Theme.accent
        }

        RangePicker { id: rangePicker }

        // ---- section selector ------------------------------------------------
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: segRow.implicitHeight + 10
            radius: Theme.radiusSmall
            color: Theme.panel
            border.width: 1
            border.color: Theme.outline

            RowLayout {
                id: segRow
                anchors.fill: parent
                anchors.leftMargin: 5
                anchors.rightMargin: 5
                anchors.topMargin: 5
                anchors.bottomMargin: 5
                spacing: 3

                Repeater {
                    id: segRepeater

                    // re-assert the pressed segment after a click breaks its binding
                    function applyExclusive() {
                        for (let i = 0; i < count; ++i) {
                            const b = itemAt(i)
                            if (b) b.checked = (root.currentSection === b.sectionKey)
                        }
                    }

                    model: [
                        { key: "cpu", label: qsTr("CPU") },
                        { key: "memory", label: qsTr("Memory") },
                        { key: "swap", label: qsTr("Swap") },
                        { key: "gpu", label: qsTr("GPU") },
                        { key: "vram", label: qsTr("VRAM") },
                        { key: "disk", label: qsTr("Disk") },
                        { key: "ethernet", label: qsTr("Ethernet") },
                        { key: "wifi", label: qsTr("Wi-Fi") }
                    ]
                    delegate: QQC.Button {
                        id: segBtn
                        required property var modelData
                        property string sectionKey: String(modelData.key)
                        Layout.fillWidth: true
                        Layout.preferredHeight: 30
                        text: modelData.label
                        checkable: true
                        flat: true
                        font.pixelSize: 12
                        palette.buttonText: segBtn.checked ? Theme.text : Theme.subtext
                        background: Rectangle {
                            radius: 7
                            color: segBtn.checked ? Qt.alpha(Theme.accent, 0.16)
                                   : (segBtn.hovered ? Qt.alpha(Theme.text, 0.05) : "transparent")
                            border.width: segBtn.checked ? 1 : 0
                            border.color: Qt.alpha(Theme.accent, 0.45)
                        }
                        Component.onCompleted: checked = (root.currentSection === sectionKey)
                        onClicked: {
                            root.currentSection = sectionKey
                            segRepeater.applyExclusive()
                        }
                    }
                }
            }
        }

        // =================== CPU =============================================
        ColumnLayout {
            Layout.fillWidth: true
            visible: root.currentSection === "cpu"
            spacing: Theme.gridSpacing

            SectionTitle { text: qsTr("Processor usage") }

            StatCard {
                Layout.fillWidth: true
                title: qsTr("CPU total · %1 threads").arg(Monitor.cpu.cores)
                iconSource: "cpu"
                valueText: App.fmtNum(root.cpuLast, 0) + " %"
                valueColor: Theme.usageColor(root.cpuLast)
                subText: qsTr("peak %1 % · min %2 %").arg(App.fmtNum(root.cpuPeak, 0))
                    .arg(App.fmtNum(root.cpuMin, 0))
                contentData: [cpuBigChart, cpuCoreBars]

                LineChartItem {
                    id: cpuBigChart
                    Layout.fillWidth: true
                    Layout.preferredHeight: 260
                    series: Monitor.cpu.usageHistory
                    lineColor: Theme.cpuColor
                    areaColor: Qt.alpha(Theme.cpuColor, 0.25)
                    maxValue: 100
                    axisUnit: " %"
                    windowSeconds: Monitor.historySeconds
                    showGrid: true
                }
                Row {
                    id: cpuCoreBars
                    Layout.fillWidth: true
                    Layout.preferredHeight: 44
                    spacing: 3
                    Repeater {
                        model: Monitor.cpu.perCore
                        Rectangle {
                            required property var modelData
                            width: (cpuCoreBars.width - cpuCoreBars.spacing
                                    * (Monitor.cpu.perCore.length - 1))
                                   / Math.max(Monitor.cpu.perCore.length, 1)
                            height: parent.height
                            radius: 2
                            color: Theme.cardHover
                            Rectangle {
                                anchors.bottom: parent.bottom
                                width: parent.width
                                radius: 2
                                height: parent.height * Math.min(Math.max(Number(modelData), 0), 100) / 100
                                color: Theme.usageColor(Number(modelData))
                                Behavior on height { NumberAnimation { duration: 350; easing.type: Easing.OutCubic } }
                            }
                        }
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                text: qsTr("Bars show per-thread usage (0–100 %).")
                font.pixelSize: 11
                color: Theme.subtext
            }

            GridLayout {
                Layout.fillWidth: true
                columns: root.width > 1300 ? 4 : root.width > 900 ? 3 : 2
                rowSpacing: Theme.gridSpacing
                columnSpacing: Theme.gridSpacing

                StatCard {
                    Layout.fillWidth: true
                    title: qsTr("Peak")
                    valueText: App.fmtNum(root.cpuPeak, 0) + " %"
                    valueColor: Theme.usageColor(root.cpuPeak)
                    subText: qsTr("in window")
                }
                StatCard {
                    Layout.fillWidth: true
                    title: qsTr("Minimum")
                    valueText: App.fmtNum(root.cpuMin, 0) + " %"
                    valueColor: Theme.usageColor(root.cpuMin)
                    subText: qsTr("in window")
                }
                StatCard {
                    Layout.fillWidth: true
                    title: qsTr("Clock")
                    valueText: Monitor.cpu.freqMhz > 0
                        ? Math.round(Monitor.cpu.freqMhz) + " MHz" : "—"
                    subText: Monitor.cpu.maxFreqMhz > 0
                        ? qsTr("max %1 MHz").arg(Math.round(Monitor.cpu.maxFreqMhz)) : ""
                }
                StatCard {
                    Layout.fillWidth: true
                    title: qsTr("Load average")
                    valueText: App.fmtNum(Monitor.cpu.load1, 2)
                    contentData: [loadRows]

                    ColumnLayout {
                        id: loadRows
                        Layout.fillWidth: true
                        spacing: 4
                        Repeater {
                            model: [
                                { k: qsTr("1 min"), v: App.fmtNum(Monitor.cpu.load1, 2) },
                                { k: qsTr("5 min"), v: App.fmtNum(Monitor.cpu.load5, 2) },
                                { k: qsTr("15 min"), v: App.fmtNum(Monitor.cpu.load15, 2) }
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
            }
        }

        // =================== MEMORY =========================================
        ColumnLayout {
            Layout.fillWidth: true
            visible: root.currentSection === "memory"
            spacing: Theme.gridSpacing

            SectionTitle { text: qsTr("Memory usage") }

            StatCard {
                Layout.fillWidth: true
                title: qsTr("RAM usage history")
                iconSource: "memory"
                valueText: App.fmtNum(root.memLast, 0) + " %"
                valueColor: Theme.usageColor(root.memLast)
                subText: qsTr("used %1 of %2").arg(App.fmtBytes(Monitor.mem.used))
                    .arg(App.fmtBytes(Monitor.mem.total))
                contentData: [memBigChart, memMeter]

                LineChartItem {
                    id: memBigChart
                    Layout.fillWidth: true
                    Layout.preferredHeight: 260
                    series: Monitor.mem.usageHistory
                    lineColor: Theme.memColor
                    areaColor: Qt.alpha(Theme.memColor, 0.25)
                    maxValue: 100
                    axisUnit: " %"
                    windowSeconds: Monitor.historySeconds
                    showGrid: true
                }
                Meter {
                    id: memMeter
                    Layout.fillWidth: true
                    value: Monitor.mem.usagePercent
                }
            }

            StatCard {
                Layout.fillWidth: true
                title: qsTr("Memory breakdown")
                contentData: [memKvCol]

                ColumnLayout {
                    id: memKvCol
                    Layout.fillWidth: true
                    spacing: 4
                    Repeater {
                        model: [
                            { k: qsTr("Total"), v: App.fmtBytes(Monitor.mem.total) },
                            { k: qsTr("Used"), v: App.fmtBytes(Monitor.mem.used) },
                            { k: qsTr("Available"), v: App.fmtBytes(Monitor.mem.available) },
                            { k: qsTr("Cached"), v: App.fmtBytes(Monitor.mem.cached) }
                        ]
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            Text {
                                text: modelData.k
                                font.pixelSize: 12
                                color: Theme.subtext
                                Layout.fillWidth: true
                            }
                            Text {
                                text: String(modelData.v)
                                font.family: "monospace"
                                font.pixelSize: 12
                                color: Theme.text
                            }
                        }
                    }
                }
            }
        }

        // =================== SWAP ===========================================
        ColumnLayout {
            Layout.fillWidth: true
            visible: root.currentSection === "swap"
            spacing: Theme.gridSpacing

            SectionTitle { text: qsTr("Swap usage") }

            StatCard {
                Layout.fillWidth: true
                visible: Monitor.mem.swapTotal > 0
                title: qsTr("Swap history")
                iconSource: "document-swap"
                valueText: App.fmtBytes(Monitor.mem.swapUsed)
                valueColor: Theme.usageColor(Monitor.mem.swapPercent)
                subText: qsTr("%1 % of %2").arg(App.fmtNum(Monitor.mem.swapPercent, 1))
                    .arg(App.fmtBytes(Monitor.mem.swapTotal))
                contentData: [swapBigChart, swapMeter]

                LineChartItem {
                    id: swapBigChart
                    Layout.fillWidth: true
                    Layout.preferredHeight: 240
                    series: Monitor.mem.swapHistory
                    lineColor: Theme.swapColor
                    areaColor: Qt.alpha(Theme.swapColor, 0.25)
                    maxValue: 100
                    axisUnit: " %"
                    windowSeconds: Monitor.historySeconds
                    showGrid: true
                }
                Meter {
                    id: swapMeter
                    Layout.fillWidth: true
                    value: Monitor.mem.swapPercent
                }
            }

            StatCard {
                Layout.fillWidth: true
                visible: Monitor.mem.swapTotal === 0
                title: qsTr("Swap")
                iconSource: "document-swap"
                valueText: qsTr("Swap is disabled")
                subText: qsTr("No swap device is active, so nothing is plotted.")
            }
        }

        // =================== GPU ============================================
        ColumnLayout {
            Layout.fillWidth: true
            visible: root.currentSection === "gpu"
            spacing: Theme.gridSpacing

            SectionTitle { text: qsTr("Graphics usage") }

            StatCard {
                Layout.fillWidth: true
                visible: Monitor.gpu.hasGpu
                title: qsTr("GPU utilization history")
                iconSource: "video-x-generic"
                valueText: Monitor.gpu.utilization >= 0
                    ? App.fmtNum(Monitor.gpu.utilization, 0) + " %" : "—"
                valueColor: Theme.usageColor(Monitor.gpu.utilization)
                subText: Monitor.gpu.devices.length
                    ? String(Monitor.gpu.devices[0].name || "") : ""
                contentData: [gpuBigChart]

                LineChartItem {
                    id: gpuBigChart
                    Layout.fillWidth: true
                    Layout.preferredHeight: 240
                    series: Monitor.gpu.utilHistory
                    lineColor: Theme.gpuColor
                    areaColor: Qt.alpha(Theme.gpuColor, 0.25)
                    maxValue: 100
                    axisUnit: " %"
                    windowSeconds: Monitor.historySeconds
                    showGrid: true
                }
            }

            GridLayout {
                Layout.fillWidth: true
                visible: Monitor.gpu.hasGpu
                columns: root.width > 1300 ? 4 : root.width > 900 ? 3 : 2
                rowSpacing: Theme.gridSpacing
                columnSpacing: Theme.gridSpacing

                StatCard {
                    Layout.fillWidth: true
                    title: qsTr("Temperature")
                    iconSource: "speedometer"
                    valueText: App.fmtTemp(Monitor.gpu.temperature)
                    valueColor: Theme.tempColor(Monitor.gpu.temperature)
                    subText: qsTr("GPU core")
                }
                StatCard {
                    Layout.fillWidth: true
                    title: qsTr("Core clock")
                    valueText: Monitor.gpu.gpuClock > 0
                        ? Math.round(Monitor.gpu.gpuClock) + " MHz" : "—"
                    subText: Monitor.gpu.memClock > 0
                        ? qsTr("memory %1 MHz").arg(Math.round(Monitor.gpu.memClock)) : ""
                }
                StatCard {
                    Layout.fillWidth: true
                    title: qsTr("Power")
                    valueText: Monitor.gpu.powerWatts >= 0
                        ? App.fmtNum(Monitor.gpu.powerWatts, 1) + " W" : "—"
                    subText: Monitor.gpu.powerLimit > 0
                        ? qsTr("%1 / %2 W max").arg(App.fmtNum(Monitor.gpu.powerWatts, 1))
                              .arg(App.fmtNum(Monitor.gpu.powerLimit, 0)) : ""
                }
                StatCard {
                    Layout.fillWidth: true
                    title: qsTr("Fan")
                    valueText: Monitor.gpu.fanPercent >= 0
                        ? Math.round(Monitor.gpu.fanPercent) + " %" : "—"
                    contentData: [fanMeter]

                    Meter {
                        id: fanMeter
                        Layout.fillWidth: true
                        value: Monitor.gpu.fanPercent
                    }
                }
            }

            StatCard {
                Layout.fillWidth: true
                visible: !Monitor.gpu.hasGpu
                title: qsTr("Graphics")
                iconSource: "video-x-generic"
                valueText: qsTr("No GPU telemetry")
                subText: qsTr("Neither NVML nor the DRM sysfs interfaces exposed a readable GPU.")
                contentData: [nvmlErrorBadge]

                Badge {
                    id: nvmlErrorBadge
                    visible: Monitor.gpu.nvmlFailed && Monitor.gpu.nvmlError.length > 0
                    text: Monitor.gpu.nvmlError
                    tint: Theme.warning
                }
            }
        }

        // =================== VRAM ===========================================
        ColumnLayout {
            Layout.fillWidth: true
            visible: root.currentSection === "vram"
            spacing: Theme.gridSpacing

            SectionTitle { text: qsTr("Video memory") }

            StatCard {
                Layout.fillWidth: true
                visible: Monitor.gpu.vramTotal > 0
                title: qsTr("VRAM used (percent history)")
                iconSource: "memory"
                valueText: App.fmtBytes(Monitor.gpu.vramUsed)
                subText: qsTr("of %1 · %2 % used").arg(App.fmtBytes(Monitor.gpu.vramTotal))
                    .arg(App.fmtNum(root.vramHist.length > 0
                        ? Number(root.vramHist[root.vramHist.length - 1])
                        : (Monitor.gpu.vramTotal > 0 ? 100 * Monitor.gpu.vramUsed / Monitor.gpu.vramTotal : -1), 1))
                contentData: [vramBigChart, vramMeter]

                LineChartItem {
                    id: vramBigChart
                    Layout.fillWidth: true
                    Layout.preferredHeight: 240
                    series: Monitor.gpu.vramHistory
                    lineColor: Theme.vramColor
                    areaColor: Qt.alpha(Theme.vramColor, 0.25)
                    maxValue: 100
                    axisUnit: " %"
                    windowSeconds: Monitor.historySeconds
                    showGrid: true
                }
                Meter {
                    id: vramMeter
                    Layout.fillWidth: true
                    value: Monitor.gpu.vramTotal > 0
                        ? 100 * Monitor.gpu.vramUsed / Monitor.gpu.vramTotal : -1
                }
            }

            StatCard {
                Layout.fillWidth: true
                visible: Monitor.gpu.vramTotal <= 0
                title: qsTr("Video memory")
                valueText: qsTr("Unavailable")
                subText: qsTr("The GPU driver does not report VRAM size for this device.")
            }
        }

        // =================== DISK ===========================================
        ColumnLayout {
            Layout.fillWidth: true
            visible: root.currentSection === "disk"
            spacing: Theme.gridSpacing

            SectionTitle { text: qsTr("Disk throughput") }

            StatCard {
                Layout.fillWidth: true
                title: qsTr("Read · MiB/s")
                iconSource: "drive-harddisk"
                valueText: "↓ " + App.fmtRate(Monitor.disk.readRate)
                subText: qsTr("device busy %1 %").arg(App.fmtNum(Monitor.disk.busyPercent, 0))
                contentData: [diskReadChart]

                LineChartItem {
                    id: diskReadChart
                    Layout.fillWidth: true
                    Layout.preferredHeight: 170
                    series: Monitor.disk.readHistory
                    lineColor: Theme.diskColor
                    areaColor: Qt.alpha(Theme.diskColor, 0.25)
                    maxValue: 0
                    axisUnit: " MiB/s"
                    windowSeconds: Monitor.historySeconds
                    showGrid: true
                }
            }

            StatCard {
                Layout.fillWidth: true
                title: qsTr("Write · MiB/s")
                iconSource: "document-save"
                valueText: "↑ " + App.fmtRate(Monitor.disk.writeRate)
                contentData: [diskWriteChart]

                LineChartItem {
                    id: diskWriteChart
                    Layout.fillWidth: true
                    Layout.preferredHeight: 170
                    series: Monitor.disk.writeHistory
                    lineColor: Qt.alpha(Theme.diskColor, 0.65)
                    areaColor: Qt.alpha(Theme.diskColor, 0.12)
                    maxValue: 0
                    axisUnit: " MiB/s"
                    windowSeconds: Monitor.historySeconds
                    showGrid: true
                }
            }

            SectionTitle { text: qsTr("Physical devices") }

            Repeater {
                // Count model, so a 1 s refresh updates the rows in place instead of
                // rebuilding them and replaying their entry animations.
                model: Monitor.disk.devices.length
                delegate: Rectangle {
                    id: perfDiskRow
                    required property int index
                    readonly property var d: Monitor.disk.devices[index]
                    visible: d !== undefined
                    Layout.fillWidth: true
                    implicitHeight: 64
                    radius: Theme.radiusSmall
                    color: Theme.card
                    border.width: 1
                    border.color: Theme.outline

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 14
                        anchors.rightMargin: 14
                        spacing: 10
                        ColumnLayout {
                            spacing: 2
                            Layout.fillWidth: true
                            Text {
                                text: String(d.name || "")
                                font.family: "monospace"
                                font.pixelSize: 12
                                font.bold: true
                                color: Theme.text
                            }
                            Text {
                                text: d.model && String(d.model).length > 0
                                    ? String(d.model) : qsTr("no model string")
                                font.pixelSize: 11
                                color: Theme.subtext
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }
                        }
                        Badge {
                            text: String(d.type || "—")
                            tint: d.rotational ? Theme.warning : Theme.success
                        }
                        Text {
                            text: App.fmtBytes(d.sizeBytes)
                            font.family: "monospace"
                            font.pixelSize: 11
                            color: Theme.subtext
                            Layout.preferredWidth: 80
                            horizontalAlignment: Text.AlignRight
                        }
                        Text {
                            text: "↓ " + App.fmtRate(Number(d.readRate))
                            font.family: "monospace"
                            font.pixelSize: 11
                            color: Theme.text
                            Layout.preferredWidth: 110
                            horizontalAlignment: Text.AlignRight
                        }
                        Text {
                            text: "↑ " + App.fmtRate(Number(d.writeRate))
                            font.family: "monospace"
                            font.pixelSize: 11
                            color: Theme.text
                            Layout.preferredWidth: 110
                            horizontalAlignment: Text.AlignRight
                        }
                    }
                }
            }

            Text {
                visible: Monitor.disk.devices.length === 0
                text: qsTr("No block devices were readable.")
                font.pixelSize: 12
                color: Theme.subtext
            }
        }

        // =================== ETHERNET =======================================
        ColumnLayout {
            Layout.fillWidth: true
            visible: root.currentSection === "ethernet"
            spacing: Theme.gridSpacing

            SectionTitle { text: qsTr("Wired network") }

            ColumnLayout {
                Layout.fillWidth: true
                visible: root.wiredIf.length > 0
                spacing: Theme.gridSpacing

                StatCard {
                    Layout.fillWidth: true
                    title: qsTr("Aggregate throughput · KiB/s")
                    iconSource: "network-wired"
                    valueText: "↓ " + App.fmtRate(Monitor.net.rxRate)
                    subText: "↑ " + App.fmtRate(Monitor.net.txRate)
                    contentData: [ethRxChart, ethTxChart]

                    LineChartItem {
                        id: ethRxChart
                        Layout.fillWidth: true
                        Layout.preferredHeight: 150
                        series: Monitor.net.rxHistory
                        lineColor: Theme.ethColor
                        areaColor: Qt.alpha(Theme.ethColor, 0.25)
                        maxValue: 0
                        axisBytes: true
                        windowSeconds: Monitor.historySeconds
                        showGrid: true
                    }
                    LineChartItem {
                        id: ethTxChart
                        Layout.fillWidth: true
                        Layout.preferredHeight: 150
                        series: Monitor.net.txHistory
                        lineColor: Qt.alpha(Theme.ethColor, 0.65)
                        areaColor: Qt.alpha(Theme.ethColor, 0.12)
                        maxValue: 0
                        axisBytes: true
                        windowSeconds: Monitor.historySeconds
                        showGrid: true
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Charts cover all interfaces; the rates below are per interface.")
                    font.pixelSize: 11
                    color: Theme.subtext
                    wrapMode: Text.WordWrap
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: root.wiredIf
                        delegate: Badge {
                            required property var modelData
                            text: "%1 · %2".arg(String(modelData.name || ""))
                                .arg(modelData.up ? qsTr("up") : qsTr("down"))
                            tint: modelData.up ? Theme.success : Theme.subtext
                        }
                    }
                }

                Repeater {
                    model: root.wiredIf
                    delegate: Rectangle {
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: 56
                        radius: Theme.radiusSmall
                        color: Theme.card
                        border.width: 1
                        border.color: Theme.outline

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 14
                            anchors.rightMargin: 14
                            spacing: 12
                            Text {
                                text: String(modelData.name || "")
                                font.family: "monospace"
                                font.pixelSize: 12
                                font.bold: true
                                color: Theme.text
                                Layout.fillWidth: true
                            }
                            Text {
                                text: modelData.speedMbps > 0
                                    ? qsTr("link %1 Mb/s").arg(Math.round(Number(modelData.speedMbps)))
                                    : qsTr("link speed n/a")
                                font.pixelSize: 11
                                color: Theme.subtext
                            }
                            Text {
                                text: "↓ " + App.fmtRate(Number(modelData.rxRate))
                                font.family: "monospace"
                                font.pixelSize: 11
                                color: Theme.text
                                Layout.preferredWidth: 110
                                horizontalAlignment: Text.AlignRight
                            }
                            Text {
                                text: "↑ " + App.fmtRate(Number(modelData.txRate))
                                font.family: "monospace"
                                font.pixelSize: 11
                                color: Theme.text
                                Layout.preferredWidth: 110
                                horizontalAlignment: Text.AlignRight
                            }
                            Text {
                                text: App.fmtBytes(Number(modelData.rxTotal))
                                font.family: "monospace"
                                font.pixelSize: 11
                                color: Theme.subtext
                                Layout.preferredWidth: 90
                                horizontalAlignment: Text.AlignRight
                            }
                        }
                    }
                }
            }

            StatCard {
                Layout.fillWidth: true
                visible: root.wiredIf.length === 0
                title: qsTr("Wired network")
                iconSource: "network-wired"
                valueText: qsTr("No wired interface")
                subText: qsTr("None of the reported interfaces is a wired adapter.")
            }
        }

        // =================== WI-FI ==========================================
        ColumnLayout {
            Layout.fillWidth: true
            visible: root.currentSection === "wifi"
            spacing: Theme.gridSpacing

            SectionTitle { text: qsTr("Wi-Fi") }

            ColumnLayout {
                Layout.fillWidth: true
                visible: root.wifiIf.length > 0
                spacing: Theme.gridSpacing

                StatCard {
                    Layout.fillWidth: true
                    title: qsTr("Aggregate throughput · KiB/s")
                    iconSource: "network-wireless"
                    valueText: "↓ " + App.fmtRate(Monitor.net.rxRate)
                    subText: "↑ " + App.fmtRate(Monitor.net.txRate)
                    contentData: [wifiRxChart, wifiTxChart]

                    LineChartItem {
                        id: wifiRxChart
                        Layout.fillWidth: true
                        Layout.preferredHeight: 150
                        series: Monitor.net.rxHistory
                        lineColor: Theme.wifiColor
                        areaColor: Qt.alpha(Theme.wifiColor, 0.25)
                        maxValue: 0
                        axisBytes: true
                        windowSeconds: Monitor.historySeconds
                        showGrid: true
                    }
                    LineChartItem {
                        id: wifiTxChart
                        Layout.fillWidth: true
                        Layout.preferredHeight: 150
                        series: Monitor.net.txHistory
                        lineColor: Qt.alpha(Theme.wifiColor, 0.65)
                        areaColor: Qt.alpha(Theme.wifiColor, 0.12)
                        maxValue: 0
                        axisBytes: true
                        windowSeconds: Monitor.historySeconds
                        showGrid: true
                    }
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Signal quality comes from /proc/net/wireless and is only listed when the kernel exports it.")
                    font.pixelSize: 11
                    color: Theme.subtext
                    wrapMode: Text.WordWrap
                }

                Repeater {
                    model: root.wifiIf
                    delegate: Rectangle {
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: wifiRow.implicitHeight + 28
                        radius: Theme.radiusSmall
                        color: Theme.card
                        border.width: 1
                        border.color: Theme.outline

                        RowLayout {
                            id: wifiRow
                            anchors.fill: parent
                            anchors.leftMargin: 14
                            anchors.rightMargin: 14
                            anchors.topMargin: 14
                            anchors.bottomMargin: 14
                            spacing: 12

                            ColumnLayout {
                                spacing: 3
                                Layout.fillWidth: true
                                Text {
                                    text: String(modelData.name || "")
                                    font.family: "monospace"
                                    font.pixelSize: 12
                                    font.bold: true
                                    color: Theme.text
                                }
                                Text {
                                    text: String(modelData.state || "—")
                                    font.pixelSize: 11
                                    color: modelData.up ? Theme.success : Theme.subtext
                                }
                            }
                            Badge {
                                text: modelData.up ? qsTr("associated") : qsTr("down")
                                tint: modelData.up ? Theme.success : Theme.subtext
                            }
                            Text {
                                text: modelData.signalDbm !== undefined
                                    ? qsTr("%1 dBm").arg(Math.round(Number(modelData.signalDbm))) : "—"
                                font.family: "monospace"
                                font.pixelSize: 11
                                color: Theme.subtext
                                Layout.preferredWidth: 80
                                horizontalAlignment: Text.AlignRight
                            }
                            Text {
                                text: modelData.linkQuality !== undefined
                                    ? qsTr("quality %1 %").arg(Math.round(Number(modelData.linkQuality))) : "—"
                                font.family: "monospace"
                                font.pixelSize: 11
                                color: Theme.subtext
                                Layout.preferredWidth: 110
                                horizontalAlignment: Text.AlignRight
                            }
                            Text {
                                text: Number(modelData.speedMbps) > 0
                                    ? qsTr("%1 Mb/s").arg(Math.round(Number(modelData.speedMbps))) : "—"
                                font.family: "monospace"
                                font.pixelSize: 11
                                color: Theme.text
                                Layout.preferredWidth: 90
                                horizontalAlignment: Text.AlignRight
                            }
                            Text {
                                text: "↓ " + App.fmtRate(Number(modelData.rxRate))
                                font.family: "monospace"
                                font.pixelSize: 11
                                color: Theme.text
                                Layout.preferredWidth: 110
                                horizontalAlignment: Text.AlignRight
                            }
                            Text {
                                text: "↑ " + App.fmtRate(Number(modelData.txRate))
                                font.family: "monospace"
                                font.pixelSize: 11
                                color: Theme.text
                                Layout.preferredWidth: 110
                                horizontalAlignment: Text.AlignRight
                            }
                        }
                    }
                }
            }

            StatCard {
                Layout.fillWidth: true
                visible: root.wifiIf.length === 0
                title: qsTr("Wi-Fi")
                iconSource: "network-wireless"
                valueText: qsTr("No wireless interface")
                subText: qsTr("No interface exposes a wireless extension point.")
            }
        }

        // bottom breathing room
        Item { Layout.preferredHeight: Theme.pageMargin }
    }
}

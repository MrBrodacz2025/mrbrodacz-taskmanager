import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// Power management page — mockup 03 (docs/EXPANSION_PLAN.md §1.1, §4 rows 16–21).
// D2: never shows a summed CPU+GPU power figure; each source is separate.
// PPD profile cards (Power.*), GPU power (Monitor.gpu), CPU power fallback.
// Page triggers Power.refresh() on first instantiation (not a timer).
Flickable {
    id: root
    property string toast: ""

    Component.onCompleted: Power.refresh()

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
            title: qsTr("Power")
            subtitle: qsTr("Power profiles and energy sources")
            actionsData: [refreshBtn]
        }

        ToolbarButton {
            id: refreshBtn
            text: qsTr("Refresh")
            iconSource: "view-refresh"
            enabled: !Power.busy
            onClicked: Power.refresh()
        }

        // ---- PPD service status ------------------------------------------------
        UnavailableNotice {
            Layout.fillWidth: true
            visible: !Power.serviceAvailable
            title: qsTr("Power-profiles daemon")
            reason: qsTr("power-profiles-daemon (or tuned-ppd) is not available on the system bus.")
            hint: qsTr("Install and enable power-profiles-daemon or tuned to manage profiles here.")
        }

        // Degraded-performance note (e.g. performance profile capped).
        Rectangle {
            Layout.fillWidth: true
            visible: Power.serviceAvailable && Power.degraded
            implicitHeight: degRow.implicitHeight + 20
            radius: Theme.radiusSmall
            color: Qt.alpha(Theme.warning, 0.10)
            border.width: 1
            border.color: Qt.alpha(Theme.warning, 0.40)
            RowLayout {
                id: degRow
                anchors { fill: parent; leftMargin: 14; rightMargin: 14 }
                spacing: 10
                Kirigami.Icon {
                    Layout.preferredWidth: 18; Layout.preferredHeight: 18
                    source: "dialog-warning"; isMask: true; color: Theme.warning
                }
                Text {
                    text: Power.degradedReason
                    font.pixelSize: 12; color: Theme.text
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                }
            }
        }

        // ---- Profile cards (Power.profiles) ------------------------------------
        SectionTitle { text: qsTr("System profiles"); visible: Power.serviceAvailable }

        Row {
            Layout.fillWidth: true
            visible: Power.serviceAvailable
            spacing: Theme.gridSpacing

            Repeater {
                model: Power.profiles
                delegate: ProfileCard {
                    required property var modelData
                    property var p: modelData
                    profileName: String(p.profile ?? "")
                    driverName:  String(p.driver  ?? "")
                    active: String(p.profile ?? "") === Power.activeProfile
                    busy: Power.busy
                    width: Math.floor((parent.width - (Power.profiles.length - 1) * Theme.gridSpacing)
                           / Math.max(Power.profiles.length, 1))
                    onApplyRequested: (name) => {
                        const err = Power.applyProfile(name)
                        if (err.length > 0) root.toast = err
                    }
                }
            }
        }

        // lastError from PPD operations
        Text {
            visible: Power.lastError.length > 0
            text: Power.lastError
            font.pixelSize: 11; color: Theme.danger; Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }

        // ---- GPU power (D2 relabel, §4 row 17) ---------------------------------
        SectionTitle { text: qsTr("GPU power (NVML)") }

        UnavailableNotice {
            Layout.fillWidth: true
            visible: !Monitor.gpu.hasGpu
            title: qsTr("GPU power")
            reason: qsTr("No GPU device enumerated")
            hint: qsTr("Power data requires NVML (NVIDIA) or a supported hwmon interface.")
        }

        GridLayout {
            Layout.fillWidth: true
            visible: Monitor.gpu.hasGpu
            columns: 2
            rowSpacing: Theme.gridSpacing
            columnSpacing: Theme.gridSpacing

            // Current GPU draw
            StatCard {
                Layout.fillWidth: true
                title: qsTr("GPU power draw")
                iconSource: "speedometer"
                valueText: Monitor.gpu.powerWatts >= 0
                    ? App.fmtNum(Monitor.gpu.powerWatts, 1) + " W" : "—"
                subText: Monitor.gpu.powerHistory.length > 1
                    ? qsTr("live (NVML)") : qsTr("no series yet")
                contentData: [gpuPowerChart]
                LineChartItem {
                    id: gpuPowerChart
                    Layout.fillWidth: true
                    Layout.preferredHeight: 100
                    series: Monitor.gpu.powerHistory
                    lineColor: Theme.warning
                    areaColor: Qt.alpha(Theme.warning, 0.25)
                    showGrid: true
                }
            }

            // GPU power limit + controls
            StatCard {
                Layout.fillWidth: true
                title: qsTr("GPU power limit")
                valueText: Monitor.gpu.powerLimit > 0
                    ? App.fmtNum(Monitor.gpu.powerLimit, 0) + " W" : "—"
                subText: Monitor.gpu.powerMinLimit > 0 && Monitor.gpu.powerMaxLimit > 0
                    ? qsTr("range %1–%2 W").arg(Math.round(Monitor.gpu.powerMinLimit))
                          .arg(Math.round(Monitor.gpu.powerMaxLimit))
                    : qsTr("range not reported by driver")
                contentData: [gpuLimitCtrl]

                RowLayout {
                    id: gpuLimitCtrl
                    Layout.fillWidth: true
                    spacing: 8

                    SpinField {
                        id: gpuLimitSpin
                        visible: Monitor.gpu.canSetPowerLimit
                        from: Monitor.gpu.powerMinLimit > 0 ? Math.round(Monitor.gpu.powerMinLimit) : 0
                        to:   Monitor.gpu.powerMaxLimit > 0 ? Math.round(Monitor.gpu.powerMaxLimit) : 999
                        value: Monitor.gpu.powerLimit > 0 ? Math.round(Monitor.gpu.powerLimit) : 180
                        suffix: " W"
                    }
                    ToolbarButton {
                        visible: Monitor.gpu.canSetPowerLimit
                        text: qsTr("Apply")
                        enabled: !Polkit.busy
                        onClicked: {
                            const err = Monitor.gpu.applyPowerLimit(gpuLimitSpin.value)
                            if (err.length > 0) root.toast = err
                        }
                    }
                    ToolbarButton {
                        visible: Monitor.gpu.canSetPowerLimit
                        text: qsTr("Restore default")
                        enabled: !Polkit.busy
                        onClicked: Monitor.gpu.restorePowerLimit()
                    }
                    // §4 rows 20/21: CPU power limit not controllable here.
                    Badge {
                        visible: !Monitor.gpu.canSetPowerLimit && Monitor.gpu.hasGpu
                        text: qsTr("No driver access")
                        tint: Theme.subtext
                    }
                }
            }
        }

        // ---- CPU power (§4 row 16) ---------------------------------------------
        SectionTitle { text: qsTr("CPU power") }

        // D2: never render a CPU+GPU sum — this is CPU-only.
        StatCard {
            Layout.fillWidth: true
            visible: Monitor.sensors.powerWatts >= 0
            title: qsTr("CPU package power")
            iconSource: "cpu"
            valueText: App.fmtNum(Monitor.sensors.powerWatts, 1) + " W"
            subText: qsTr("from RAPL / hwmon power interface")
        }

        // §4 row 16: power not readable (root or no meter)
        UnavailableNotice {
            Layout.fillWidth: true
            visible: Monitor.sensors.powerWatts < 0
            title: qsTr("CPU power")
            reason: Monitor.sensors.powerAbsentReason === "root"
                ? qsTr("CPU power draw is not readable without root")
                : qsTr("No CPU package power interface is exposed by the kernel.")
            hint: qsTr("RAPL / amd_energy sysfs nodes require elevated permissions on this host.")
        }

        // §4 row 18: no CPU power history
        Text {
            visible: Monitor.sensors.powerWatts < 0
            text: qsTr("CPU power series unavailable")
            font.pixelSize: 11; color: Theme.subtext; opacity: 0.75
        }

        // ---- Fan sensors (§4 row 19) -------------------------------------------
        SectionTitle { text: qsTr("CPU fans") }

        Repeater {
            model: Monitor.sensors.fans
            delegate: Rectangle {
                required property var modelData
                property var f: modelData
                Layout.fillWidth: true
                implicitHeight: 34
                radius: Theme.radiusSmall
                color: Theme.card
                border.width: 1
                border.color: Theme.outline
                RowLayout {
                    anchors { fill: parent; leftMargin: 12; rightMargin: 12 }
                    spacing: 8
                    Text {
                        text: String(f.label ?? "")
                        font.pixelSize: 12; color: Theme.text
                        Layout.fillWidth: true; elide: Text.ElideRight
                    }
                    Text {
                        text: Number(f.rpm) >= 0 ? Math.round(Number(f.rpm)) + " RPM" : "—"
                        font.family: "monospace"; font.pixelSize: 12; font.bold: true
                        color: Theme.accent
                        Layout.preferredWidth: 90; horizontalAlignment: Text.AlignRight
                    }
                }
            }
        }

        // §4 row 19: no fan sensor is exposed
        UnavailableNotice {
            Layout.fillWidth: true
            visible: Monitor.sensors.fans.length === 0
            title: qsTr("Fans")
            reason: qsTr("No fan sensor is exposed")
            hint: qsTr("A motherboard sensor driver exporting fan channels (it87, nct677x) would add them.")
        }

        Item { Layout.preferredHeight: Theme.pageMargin }
    }

    // Simple inline toast for power-operation errors.
    Text {
        anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter }
        anchors.bottomMargin: 12
        text: root.toast
        visible: root.toast.length > 0
        font.pixelSize: 12; color: "#FFFFFF"
        Rectangle {
            anchors.fill: parent; anchors.margins: -8; z: -1
            radius: Theme.radiusSmall
            color: Theme.danger
        }
        Timer {
            running: root.toast.length > 0
            interval: 4000
            onTriggered: root.toast = ""
        }
    }
}

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// Gaming section — mockup 01 (docs/EXPANSION_PLAN.md).
// One instance serves all four nav aliases (ids 12 / 12a / 12b / 12c) through
// the `section` property: "gaming", "overlay", "obs", "optimize".
Flickable {
    id: root

    // Set by Main.qml via window.gamingSection. Default: the main gaming view.
    property string section: "gaming"

    readonly property var gameList: Monitor.games.games
    readonly property var utilHist: Monitor.gpu.utilHistory
    readonly property real vramPercent: Monitor.gpu.vramTotal > 0
        ? 100 * Monitor.gpu.vramUsed / Monitor.gpu.vramTotal : -1

    // Trigger inventory scan on first instantiation (class E, not on a timer).
    Component.onCompleted: GameSuite.refresh()

    contentHeight: col.height + 2 * Theme.pageMargin
    boundsBehavior: Flickable.DragOverBounds
    clip: true

    ColumnLayout {
        id: col
        x: Theme.pageMargin
        y: Theme.pageMargin
        width: root.width - 2 * Theme.pageMargin
        spacing: Theme.gridSpacing

        // ---- shared page header (title/subtitle follow section) ----------------
        PageHeader {
            title: root.section === "overlay"  ? qsTr("MangoHud Overlay")
                 : root.section === "obs"      ? qsTr("OBS Streaming")
                 : root.section === "optimize" ? qsTr("Game Optimization")
                 : qsTr("Gaming Monitor")
            subtitle: root.section === "overlay"  ? qsTr("Installed games and overlay configuration")
                        : root.section === "obs"      ? qsTr("OBS detection and status")
                        : root.section === "optimize" ? qsTr("Resource state and tuning hints")
                        : qsTr("Live telemetry while playing")
            actionsData: [tickBadge]
        }

        Badge {
            id: tickBadge
            visible: root.section === "gaming"
            text: qsTr("refresh %1 ms").arg(Monitor.refreshMs)
            tint: Theme.subtext
        }

        // ===================================================================
        // SECTION "gaming" — the existing main content
        // ===================================================================
        Item {
            Layout.fillWidth: true
            implicitHeight: gamingCol.height
            visible: root.section === "gaming"

            ColumnLayout {
                id: gamingCol
                width: parent.width
                spacing: Theme.gridSpacing

                // engine detection summary
                Flow {
                    Layout.fillWidth: true
                    spacing: 8

                    Badge {
                        visible: Monitor.games.anyGameRunning
                        text: qsTr("%1 game(s) detected").arg(Monitor.games.games.length)
                        tint: Theme.success
                    }
                    Badge {
                        visible: !Monitor.games.anyGameRunning
                        text: qsTr("No game detected")
                        tint: Theme.subtext
                    }
                    Badge {
                        visible: Monitor.games.steamRunning
                        text: qsTr("Steam")
                        tint: Theme.accent
                    }
                    Badge {
                        visible: Monitor.games.mangohudSeen
                        text: qsTr("MangoHud data")
                        tint: Theme.success
                    }
                    Badge {
                        id: mangohudHint
                        visible: !Monitor.games.mangohudSeen
                        text: qsTr("MangoHud off")
                        tint: Theme.warning
                        MouseArea {
                            id: hudArea
                            anchors.fill: parent
                            hoverEnabled: true
                            acceptedButtons: Qt.NoButton
                        }
                        QQC.ToolTip.visible: hudArea.containsMouse
                        QQC.ToolTip.text: qsTr("Per-game FPS and frametime are read from MangoHud logs only. Launch the game with MANGOHUD=1 (or enable MangoHud in Lutris/Steam) for these fields to appear.")
                        QQC.ToolTip.delay: 400
                    }
                    Badge {
                        visible: Monitor.games.obsRunning
                        text: qsTr("OBS running")
                        tint: Theme.info
                    }
                }

                // GPU telemetry
                SectionTitle { text: qsTr("Primary GPU") }

                StatCard {
                    Layout.fillWidth: true
                    visible: !Monitor.gpu.hasGpu
                    title: qsTr("GPU telemetry")
                    iconSource: "video-x-generic"
                    valueText: qsTr("No GPU readable")
                    subText: qsTr("Neither NVML nor the DRM sysfs interfaces returned a device.")
                    contentData: [gpuErrorBadge]
                    Badge {
                        id: gpuErrorBadge
                        visible: Monitor.gpu.nvmlFailed && Monitor.gpu.nvmlError.length > 0
                        text: Monitor.gpu.nvmlError
                        tint: Theme.warning
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    visible: Monitor.gpu.hasGpu
                    columns: root.width > 1500 ? 3 : 2
                    rowSpacing: Theme.gridSpacing
                    columnSpacing: Theme.gridSpacing

                    StatCard {
                        Layout.fillWidth: true
                        title: qsTr("GPU utilization")
                        iconSource: "video-x-generic"
                        valueText: Monitor.gpu.utilization >= 0
                            ? App.fmtNum(Monitor.gpu.utilization, 0) + " %" : "—"
                        valueColor: Theme.usageColor(Monitor.gpu.utilization)
                        subText: Monitor.gpu.devices.length
                            ? String(Monitor.gpu.devices[0].name || "") : ""
                        contentData: [gameGpuChart]
                        LineChartItem {
                            id: gameGpuChart
                            Layout.fillWidth: true
                            Layout.preferredHeight: 100
                            series: Monitor.gpu.utilHistory
                            lineColor: Theme.accent
                            areaColor: Qt.alpha(Theme.accent, 0.25)
                            maxValue: 100
                            showGrid: true
                        }
                    }

                    StatCard {
                        Layout.fillWidth: true
                        title: qsTr("VRAM")
                        iconSource: "memory"
                        valueText: Monitor.gpu.vramTotal > 0
                            ? App.fmtBytes(Monitor.gpu.vramUsed) : qsTr("unavailable")
                        valueColor: Theme.usageColor(root.vramPercent)
                        subText: Monitor.gpu.vramTotal > 0
                            ? qsTr("of %1 · %2 % used").arg(App.fmtBytes(Monitor.gpu.vramTotal))
                                  .arg(App.fmtNum(root.vramPercent, 1))
                            : qsTr("driver reports no size")
                    }

                    StatCard {
                        Layout.fillWidth: true
                        title: qsTr("GPU temperature")
                        iconSource: "speedometer"
                        valueText: App.fmtTemp(Monitor.gpu.temperature)
                        valueColor: Theme.tempColor(Monitor.gpu.temperature)
                    }

                    StatCard {
                        Layout.fillWidth: true
                        title: qsTr("Power draw")
                        valueText: Monitor.gpu.powerWatts >= 0
                            ? App.fmtNum(Monitor.gpu.powerWatts, 1) + " W" : "—"
                        subText: Monitor.gpu.powerLimit > 0
                            ? qsTr("limit %1 W").arg(App.fmtNum(Monitor.gpu.powerLimit, 0))
                            : qsTr("no power limit reported")
                    }
                }

                // CPU while gaming
                SectionTitle { text: qsTr("CPU while gaming") }

                StatCard {
                    Layout.fillWidth: true
                    visible: Monitor.cpu.usage >= 0
                    title: qsTr("CPU total · %1 threads").arg(Monitor.cpu.cores)
                    iconSource: "cpu"
                    valueText: Monitor.cpu.usage < 0 ? "—" : App.fmtNum(Monitor.cpu.usage, 0) + " %"
                    valueColor: Theme.usageColor(Monitor.cpu.usage)
                    subText: qsTr("load %1 · %2 MHz").arg(App.fmtNum(Monitor.cpu.load1, 2))
                        .arg(Monitor.cpu.freqMhz > 0 ? Math.round(Monitor.cpu.freqMhz) : "—")
                    contentData: [gamingCpuChart]
                    LineChartItem {
                        id: gamingCpuChart
                        Layout.fillWidth: true
                        Layout.preferredHeight: 100
                        series: Monitor.cpu.usageHistory
                        lineColor: Theme.accent
                        areaColor: Qt.alpha(Theme.accent, 0.25)
                        maxValue: 100
                        showGrid: true
                    }
                }

                // Active games
                SectionTitle { text: qsTr("Active games") }

                Repeater {
                    model: root.gameList
                    delegate: GameCard {
                        required property var modelData
                        Layout.fillWidth: true
                        game: modelData
                    }
                }

                // Empty state (§4 row 7)
                Rectangle {
                    Layout.fillWidth: true
                    visible: !Monitor.games.anyGameRunning
                    implicitHeight: emptyCol.implicitHeight + 56
                    radius: Theme.radius
                    color: Theme.card
                    border.width: 1
                    border.color: Theme.outline

                    ColumnLayout {
                        id: emptyCol
                        anchors.centerIn: parent
                        spacing: 10
                        Kirigami.Icon {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: 56; Layout.preferredHeight: 56
                            source: "input-gaming"; fallback: "application-x-executable"
                            isMask: true; color: Theme.subtext
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("No game running")
                            font: Theme.h2; color: Theme.text
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.maximumWidth: Math.min(560, root.width - 2 * Theme.pageMargin)
                            text: qsTr("Detection covers Steam, Proton, Wine, Lutris and Gamescope titles. Launch a game and it appears here with live GPU, CPU and (with MangoHud) frame telemetry.")
                            font.pixelSize: 12; color: Theme.subtext
                            horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                        }
                    }
                }
            }
        }

        // ===================================================================
        // SECTION "overlay" — MangoHud overlay & installed-game inventory
        // ===================================================================
        Item {
            Layout.fillWidth: true
            implicitHeight: overlayCol.height
            visible: root.section === "overlay"

            ColumnLayout {
                id: overlayCol
                width: parent.width
                spacing: Theme.gridSpacing

                // ---- integration summary badges ---------------------------------
                SectionTitle { text: qsTr("Detected tools") }

                Flow {
                    Layout.fillWidth: true
                    spacing: 8

                    IntegrationBadge {
                        toolName: "Steam"
                        state: GameSuite.steamDetected ? (Monitor.games.steamRunning ? 2 : 1) : 0
                        detail: GameSuite.gameCount > 0
                            ? qsTr("%1 games").arg(GameSuite.gameCount) : ""
                        iconSource: "steam"
                        tooltip: qsTr("Steam library parsed from appmanifest_*.acf")
                    }
                    IntegrationBadge {
                        toolName: "Lutris"
                        state: GameSuite.lutrisDetected ? 1 : 0
                        iconSource: "applications-games"
                        tooltip: qsTr("lutris binary found on PATH")
                    }
                    IntegrationBadge {
                        toolName: "MangoHud"
                        state: Monitor.games.mangohudSeen ? 2
                             : GameSuite.mangohudInstalled ? 1 : 0
                        detail: GameSuite.mangohudConfigured ? qsTr("configured") : ""
                        iconSource: "speedometer"
                        tooltip: qsTr("FPS/frametime data is read only from a live MangoHud log, not from the installed package (§4 row 7).")
                    }
                    IntegrationBadge {
                        toolName: qsTr("Proton runtimes")
                        state: GameSuite.protonVersions.length > 0 ? 1 : 0
                        detail: GameSuite.protonVersions.length > 0
                            ? qsTr("%1 available").arg(GameSuite.protonVersions.length) : ""
                        iconSource: "system-run"
                    }
                }

                // §4 row 6 — GameMode note
                UnavailableNotice {
                    Layout.fillWidth: true
                    title: qsTr("GameMode")
                    reason: qsTr("Game Mode has no profiles — on/off only")
                    hint: qsTr("gamemoded is controlled by the game launcher (Steam, Lutris, gamescope). This app reads the state but cannot change it.")
                }

                // ---- MangoHud status -------------------------------------------
                SectionTitle { text: qsTr("MangoHud status") }

                UnavailableNotice {
                    Layout.fillWidth: true
                    visible: !Monitor.games.mangohudSeen
                    title: qsTr("FPS / Frametime")
                    reason: qsTr("Not detected in running games")
                    hint: qsTr("Launch a game with MANGOHUD=1 or enable MangoHud in Steam/Lutris settings for this game to see live frame stats.")
                }

                Text {
                    visible: Monitor.games.mangohudSeen
                    text: qsTr("MangoHud stats log is active — FPS and frametime shown on the Gaming tab.")
                    font.pixelSize: 12; color: Theme.success
                }

                // ---- installed games (GameSuiteModel.installed) -----------------
                SectionTitle { text: qsTr("Installed games") }

                Text {
                    visible: GameSuite.busy
                    text: qsTr("Scanning Steam library…")
                    font.pixelSize: 12; color: Theme.subtext
                }

                Repeater {
                    model: GameSuite.installed
                    delegate: Rectangle {
                        required property var modelData
                        property var g: modelData
                        readonly property string gName: String(g.name ?? "")
                        // Is this game currently running? (join via pidByName)
                        readonly property int livePid: Number(Monitor.games.pidByName[gName] ?? -1)
                        readonly property bool isRunning: livePid > 0

                        Layout.fillWidth: true
                        implicitHeight: instCol.implicitHeight + 24
                        radius: Theme.radiusSmall
                        color: Theme.card
                        border.width: 1
                        border.color: isRunning ? Qt.alpha(Theme.success, 0.5) : Theme.outline

                        ColumnLayout {
                            id: instCol
                            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
                            spacing: 6

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Kirigami.Icon {
                                    Layout.preferredWidth: 16; Layout.preferredHeight: 16
                                    source: "input-gaming"; isMask: true
                                    color: isRunning ? Theme.success : Theme.subtext
                                }
                                Text {
                                    text: gName
                                    font.pixelSize: 13; font.bold: true; color: Theme.text
                                    Layout.fillWidth: true; elide: Text.ElideRight
                                }
                                // MangoHud preset badge (§4 row 2)
                                Badge {
                                    visible: g.mangohudPreset === true
                                    text: qsTr("MangoHud preset")
                                    tint: Theme.success
                                }
                                Badge {
                                    visible: isRunning
                                    text: qsTr("Running · PID %1").arg(livePid)
                                    tint: Theme.success
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 14
                                Text {
                                    text: "AppID: " + String(g.appid ?? "—")
                                    font.family: "monospace"; font.pixelSize: 11; color: Theme.subtext
                                }
                                Text {
                                    visible: Number(g.sizeMb) > 0
                                    text: qsTr("%1 MB on disk").arg(Math.round(Number(g.sizeMb)))
                                    font.family: "monospace"; font.pixelSize: 11; color: Theme.subtext
                                }
                                Item { Layout.fillWidth: true }
                            }
                        }
                    }
                }

                // Empty / not-detected state
                Text {
                    visible: !GameSuite.steamDetected && GameSuite.installed.length === 0 && !GameSuite.busy
                    text: qsTr("No Steam library was found. Install a game or enable Steam to populate this list.")
                    font.pixelSize: 12; color: Theme.subtext; Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                }
            }
        }

        // ===================================================================
        // SECTION "obs" — OBS Streaming detection
        // ===================================================================
        Item {
            Layout.fillWidth: true
            implicitHeight: obsCol.height
            visible: root.section === "obs"

            ColumnLayout {
                id: obsCol
                width: parent.width
                spacing: Theme.gridSpacing

                SectionTitle { text: qsTr("OBS Studio") }

                // OBS running indicator
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    StatusDot {
                        tint: Monitor.games.obsRunning ? Theme.success : Theme.subtext
                        text: Monitor.games.obsRunning
                            ? qsTr("OBS is running") : qsTr("OBS is not running")
                        pulse: Monitor.games.obsRunning
                    }

                    Badge {
                        visible: GameSuite.obsInstalled
                        text: qsTr("Installed")
                        tint: Theme.success
                    }
                }

                // §4 row 34: OBS is installed on this host; "Nie wykryto" is wrong.
                // Detection drives the state, never hardcoded.
                UnavailableNotice {
                    Layout.fillWidth: true
                    visible: !GameSuite.obsInstalled
                    title: qsTr("OBS Studio")
                    reason: qsTr("Not detected in running games")
                    hint: qsTr("Install obs-studio from the Fedora repositories to enable streaming detection.")
                }

                Panel {
                    Layout.fillWidth: true
                    title: qsTr("Streaming tips")

                    ColumnLayout {
                        id: obsTipsCol
                        Layout.fillWidth: true
                        spacing: 6

                        Repeater {
                            model: [
                                { label: qsTr("GPU utilisation"), value: Monitor.gpu.utilization >= 0
                                      ? Math.round(Monitor.gpu.utilization) + " %" : "—" },
                                { label: qsTr("VRAM used"),       value: Monitor.gpu.vramTotal > 0
                                      ? qsTr("%1 of %2").arg(App.fmtBytes(Monitor.gpu.vramUsed))
                                            .arg(App.fmtBytes(Monitor.gpu.vramTotal)) : "—" },
                                { label: qsTr("CPU total"),       value: Monitor.cpu.usage >= 0
                                      ? Math.round(Monitor.cpu.usage) + " %" : "—" },
                                { label: qsTr("RAM used"),        value: qsTr("%1 of %2").arg(App.fmtBytes(Monitor.mem.used))
                                      .arg(App.fmtBytes(Monitor.mem.total)) }
                            ]
                            delegate: KVRow {
                                required property var modelData
                                label: modelData.label
                                value: modelData.value
                            }
                        }
                    }
                }

                // No dead "Launch OBS" button without a verified launch API.
                Text {
                    visible: GameSuite.obsInstalled && !Monitor.games.obsRunning
                    text: qsTr("Start OBS from the KDE application launcher to begin streaming.")
                    font.pixelSize: 12; color: Theme.subtext
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                }
            }
        }

        // ===================================================================
        // SECTION "optimize" — Game optimization hints
        // ===================================================================
        Item {
            Layout.fillWidth: true
            implicitHeight: optCol.height
            visible: root.section === "optimize"

            ColumnLayout {
                id: optCol
                width: parent.width
                spacing: Theme.gridSpacing

                SectionTitle { text: qsTr("System resource state") }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 3
                    rowSpacing: Theme.gridSpacing
                    columnSpacing: Theme.gridSpacing

                    StatCard {
                        Layout.fillWidth: true
                        title: qsTr("CPU")
                        iconSource: "cpu"
                        valueText: Monitor.cpu.usage >= 0
                            ? Math.round(Monitor.cpu.usage) + " %" : "—"
                        valueColor: Theme.usageColor(Monitor.cpu.usage)
                        subText: qsTr("load %1").arg(App.fmtNum(Monitor.cpu.load1, 2))
                    }
                    StatCard {
                        Layout.fillWidth: true
                        title: qsTr("RAM")
                        iconSource: "memory"
                        valueText: Math.round(Monitor.mem.usagePercent) + " %"
                        valueColor: Theme.usageColor(Monitor.mem.usagePercent)
                        subText: qsTr("%1 of %2").arg(App.fmtBytes(Monitor.mem.used))
                            .arg(App.fmtBytes(Monitor.mem.total))
                    }
                    StatCard {
                        Layout.fillWidth: true
                        title: qsTr("GPU")
                        iconSource: "video-x-generic"
                        valueText: Monitor.gpu.utilization >= 0
                            ? Math.round(Monitor.gpu.utilization) + " %" : "—"
                        valueColor: Theme.usageColor(Monitor.gpu.utilization)
                        subText: Monitor.gpu.temperature >= 0
                            ? App.fmtTemp(Monitor.gpu.temperature) : ""
                    }
                }

                SectionTitle { text: qsTr("GPU power limit") }

                // GPU power limit card: shows current, allows adjustment via Polkit.
                // When no limit is set or NVML is absent, show the §4 fallback.
                StatCard {
                    Layout.fillWidth: true
                    title: qsTr("GPU power")
                    iconSource: "speedometer"
                    valueText: Monitor.gpu.powerWatts >= 0
                        ? App.fmtNum(Monitor.gpu.powerWatts, 1) + " W" : "—"
                    subText: Monitor.gpu.powerLimit > 0
                        ? qsTr("limit %1 W (range %2–%3 W)")
                              .arg(App.fmtNum(Monitor.gpu.powerLimit, 0))
                              .arg(Monitor.gpu.powerMinLimit > 0 ? Math.round(Monitor.gpu.powerMinLimit) : "?")
                              .arg(Monitor.gpu.powerMaxLimit > 0 ? Math.round(Monitor.gpu.powerMaxLimit) : "?")
                        : qsTr("no power limit reported")
                    contentData: [gpuLimitRow]

                    RowLayout {
                        id: gpuLimitRow
                        Layout.fillWidth: true
                        spacing: 10

                        Text {
                            visible: Monitor.gpu.canSetPowerLimit
                            text: qsTr("Apply limit:")
                            font.pixelSize: 12; color: Theme.subtext
                        }
                        SpinField {
                            id: limitSpin
                            visible: Monitor.gpu.canSetPowerLimit
                            from: Monitor.gpu.powerMinLimit > 0 ? Math.round(Monitor.gpu.powerMinLimit) : 0
                            to:   Monitor.gpu.powerMaxLimit > 0 ? Math.round(Monitor.gpu.powerMaxLimit) : 999
                            value: Monitor.gpu.powerLimit > 0 ? Math.round(Monitor.gpu.powerLimit) : 180
                            suffix: " W"
                        }
                        ToolbarButton {
                            visible: Monitor.gpu.canSetPowerLimit
                            text: qsTr("Apply")
                            enabled: !Polkit.busy && limitSpin.value >= limitSpin.from
                            onClicked: {
                                const err = Monitor.gpu.applyPowerLimit(limitSpin.value)
                                if (err.length > 0) limitFeedback.text = err
                            }
                        }
                        ToolbarButton {
                            visible: Monitor.gpu.canSetPowerLimit
                            text: qsTr("Restore default")
                            enabled: !Polkit.busy
                            onClicked: Monitor.gpu.restorePowerLimit()
                        }
                        // Inline error text (no Toast dependency to keep this card simple).
                        Text {
                            id: limitFeedback
                            font.pixelSize: 11; color: Theme.danger
                            Layout.preferredWidth: 120; wrapMode: Text.WordWrap
                        }
                    }
                }

                // §4 rows 16–21: CPU power limit is not controllable here.
                UnavailableNotice {
                    Layout.fillWidth: true
                    title: qsTr("CPU power limit")
                    reason: qsTr("Not supported (no driver access)")
                    hint: qsTr("AMD pstate power limit requires root or a dedicated D-Bus service.")
                }

                // GameMode note
                UnavailableNotice {
                    Layout.fillWidth: true
                    title: qsTr("GameMode")
                    reason: qsTr("Game Mode has no profiles — on/off only")
                    hint: qsTr("Feral GameMode sets CPU governor and I/O priority automatically when a game calls it. This app reads the state but cannot toggle it.")
                }

                // MangoHud tip (§4 rows 2+4)
                UnavailableNotice {
                    Layout.fillWidth: true
                    visible: !Monitor.games.mangohudSeen
                    title: qsTr("Enable MangoHud for FPS overlay")
                    reason: qsTr("FPS appears when a game runs with the MangoHud overlay")
                    hint: qsTr("Enable MangoHud logging to collect frametimes")
                }
            }
        }

        Item { Layout.preferredHeight: Theme.pageMargin }
    }
}

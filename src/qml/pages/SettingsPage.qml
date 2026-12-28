import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// Settings — the whole SettingsController surface, four cards, two columns.
// Every control writes straight through to QSettings. Theme, accent, animations
// and chart colours are live bindings; the values that need a restart say so.
Item {
    id: root

    // Main.qml keeps a 900 px minimum, so the single-column branch is a
    // defensive fallback for embedded / future window modes.
    property bool compact: width < 900
    property string editingKey: ""          // chart colour being edited
    property string customAccentDraft: ""   // survives a card re-parent on resize

    readonly property var accentList: [
        "#FF7800", "#FF5C8A", "#A855F7", "#3D8BFF",
        "#22D3EE", "#22C55E", "#EAB308", "#F43F5E"
    ]
    readonly property var themeModes: [
        { mode: "dark",   label: qsTr("Dark") },
        { mode: "light",  label: qsTr("Light") },
        { mode: "system", label: qsTr("System") }
    ]
    readonly property var refreshOptions: [
        { value: "250",  label: qsTr("0.25 s") },
        { value: "500",  label: qsTr("0.5 s") },
        { value: "1000", label: qsTr("1 s") },
        { value: "2000", label: qsTr("2 s") },
        { value: "5000", label: qsTr("5 s") }
    ]
    readonly property var historyOptions: [
        { value: "30",  label: qsTr("30 s") },
        { value: "60",  label: qsTr("60 s") },
        { value: "120", label: qsTr("120 s") },
        { value: "300", label: qsTr("300 s") }
    ]
    // SettingsController stores "c" / "f"; AppController::fmtTemp compares
    // against QLatin1String("f") and treats anything else as Celsius.
    readonly property var tempUnits: [
        { value: "c", label: qsTr("°C") },
        { value: "f", label: qsTr("°F") }
    ]
    readonly property var scaleOptions: [
        { value: "75",  label: qsTr("75 %") },
        { value: "90",  label: qsTr("90 %") },
        { value: "100", label: qsTr("100 %") },
        { value: "110", label: qsTr("110 %") },
        { value: "125", label: qsTr("125 %") },
        { value: "150", label: qsTr("150 %") },
        { value: "175", label: qsTr("175 %") },
        { value: "200", label: qsTr("200 %") }
    ]
    // App.languages is built in main.cpp from the compiled catalogs it finds, so a
    // new .ts file shows up here without touching this page.
    readonly property var langOptions: {
        const options = [{ value: "system", label: qsTr("Follow system") }]
        for (const code of App.languages)
            options.push({ value: code, label: App.languageName(code) })
        return options
    }
    readonly property var chartKeys: [
        { key: "cpu",  label: qsTr("CPU") },
        { key: "mem",  label: qsTr("Memory") },
        { key: "swap", label: qsTr("SWAP") },
        { key: "gpu",  label: qsTr("GPU") },
        { key: "vram", label: qsTr("VRAM") },
        { key: "disk", label: qsTr("Disks") },
        { key: "eth",  label: qsTr("Ethernet") },
        { key: "wifi", label: qsTr("Wi-Fi") },
        { key: "temp", label: qsTr("Temperature") }
    ]
    readonly property var alertRows: [
        { title: qsTr("CPU temperature"), temp: true,
          desc: qsTr("Alert when the processor reaches this temperature"),
          sw: "notifyCpuTemp", thr: "cpuTempThreshold", lo: 40, hi: 120 },
        { title: qsTr("GPU temperature"), temp: true,
          desc: qsTr("Alert when the graphics card reaches this temperature"),
          sw: "notifyGpuTemp", thr: "gpuTempThreshold", lo: 40, hi: 120 },
        { title: qsTr("CPU usage"), temp: false,
          desc: qsTr("Alert when total CPU load reaches this share"),
          sw: "notifyCpuUsage", thr: "cpuUsageThreshold", lo: 10, hi: 100 },
        { title: qsTr("GPU usage"), temp: false,
          desc: qsTr("Alert when GPU utilisation reaches this share"),
          sw: "notifyGpuUsage", thr: "gpuUsageThreshold", lo: 10, hi: 100 },
        { title: qsTr("RAM usage"), temp: false,
          desc: qsTr("Alert when used memory reaches this share"),
          sw: "notifyRamUsage", thr: "ramUsageThreshold", lo: 10, hi: 100 },
        { title: qsTr("VRAM usage"), temp: false,
          desc: qsTr("Alert when dedicated graphics memory reaches this share"),
          sw: "notifyVramUsage", thr: "vramUsageThreshold", lo: 10, hi: 100 },
        { title: qsTr("Low free disk space"), temp: false,
          desc: qsTr("Alert when a mounted filesystem drops below this much free space"),
          sw: "notifyDiskSpace", thr: "diskFreeThreshold", lo: 1, hi: 90 }
    ]

    readonly property bool useFahrenheit: Settings.temperatureUnit === "f"
    readonly property bool scalePending: Settings.uiScale !== App.uiScale
    readonly property int alertsEnabled: enabledAlertCount()

    function enabledAlertCount() {
        let n = 0
        for (const r of root.alertRows)
            if (Settings[r.sw])
                n++
        return n
    }
    function isHex(s) {
        return /^#[0-9A-Fa-f]{6}$/.test(String(s).trim())
    }
    // Palette entries are upper case, free-typed values are lower cased, so the
    // selected state has to ignore case.
    function isAccent(hex) {
        return String(Settings.accentColor).toLowerCase() === String(hex).toLowerCase()
    }
    function toFahrenheit(c) { return Math.round(c * 9.0 / 5.0 + 32.0) }
    function toCelsius(f) { return Math.round((f - 32.0) * 5.0 / 9.0) }
    function chartLabel(key) {
        for (const r of root.chartKeys)
            if (r.key === key)
                return r.label
        return key
    }
    // Thresholds are stored in Celsius; present them in the chosen unit and
    // convert back on the way in so the two never disagree.
    function thrMin(r) { return r.temp ? (root.useFahrenheit ? 104 : r.lo) : r.lo }
    function thrMax(r) { return r.temp ? (root.useFahrenheit ? 248 : r.hi) : r.hi }
    function thrGet(r) {
        const v = Settings[r.thr]
        return r.temp && root.useFahrenheit ? root.toFahrenheit(v) : v
    }
    function thrSet(r, v) {
        Settings[r.thr] = r.temp && root.useFahrenheit ? root.toCelsius(v) : v
    }
    function thrSuffix(r) {
        if (!r.temp)
            return "%"
        return root.useFahrenheit ? " °F" : " °C"
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.pageMargin
        anchors.rightMargin: Theme.pageMargin
        anchors.topMargin: Theme.pageMargin
        anchors.bottomMargin: Theme.pageMargin
        spacing: 12

        PageHeader {
            title: qsTr("Settings")
            subtitle: qsTr("Appearance, monitoring, alerts and application behaviour")
        }

        QQC.ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 240
            padding: 0
            clip: true

            contentItem: Flickable {
                id: scroller
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                contentWidth: width
                contentHeight: gridCol.implicitHeight + 4

                ColumnLayout {
                    id: gridCol
                    width: scroller.width
                    spacing: Theme.gridSpacing

                    // ---- row 1 / column pair (wide) ---------------------------
                    RowLayout {
                        id: rowTop
                        Layout.fillWidth: true
                        visible: !root.compact
                        spacing: Theme.gridSpacing

                        Loader {
                            Layout.fillWidth: true
                            Layout.preferredWidth: (rowTop.width - Theme.gridSpacing) / 2
                            active: !root.compact
                            sourceComponent: appearanceCard
                        }
                        Loader {
                            Layout.fillWidth: true
                            Layout.preferredWidth: (rowTop.width - Theme.gridSpacing) / 2
                            active: !root.compact
                            sourceComponent: monitoringCard
                        }
                    }

                    // ---- row 2 / column pair (wide) ---------------------------
                    RowLayout {
                        id: rowBottom
                        Layout.fillWidth: true
                        visible: !root.compact
                        spacing: Theme.gridSpacing

                        Loader {
                            Layout.fillWidth: true
                            Layout.preferredWidth: (rowBottom.width - Theme.gridSpacing) / 2
                            active: !root.compact
                            sourceComponent: notificationsCard
                        }
                        Loader {
                            Layout.fillWidth: true
                            Layout.preferredWidth: (rowBottom.width - Theme.gridSpacing) / 2
                            active: !root.compact
                            sourceComponent: behaviourCard
                        }
                    }

                    // ---- single column (narrow): one card per RowLayout --------
                    Repeater {
                        model: root.compact
                               ? [appearanceCard, monitoringCard, notificationsCard, behaviourCard]
                               : []
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            Loader {
                                Layout.fillWidth: true
                                active: true
                                sourceComponent: modelData
                            }
                        }
                    }
                }
            }
        }

        // the design puts the reset action under the cards, centred
        ToolbarButton {
            id: resetButton
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Restore defaults")
            iconSource: "edit-undo"
            destructive: true
            onClicked: resetDialog.open()
        }
    }

    // ==========================================================================
    //  Card 1 — Appearance
    // ==========================================================================
    Component {
        id: appearanceCard

        Panel {
            title: qsTr("Appearance")
            iconSource: "preferences-desktop-display"
            tint: Theme.accent

            Text {
                text: qsTr("Interface theme")
                font.pixelSize: 12
                font.bold: true
                font.letterSpacing: 0.6
                color: Theme.subtext
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.gridSpacing

                Repeater {
                    model: root.themeModes
                    delegate: ColumnLayout {
                        id: themeCol
                        required property var modelData
                        readonly property bool active: Settings.theme === modelData.mode

                        Layout.fillWidth: true
                        Layout.maximumWidth: 210
                        spacing: 6

                        ThemeThumb {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 86
                            mode: modelData.mode
                            accent: Theme.accent
                            selected: themeCol.active
                            onPicked: Settings.theme = modelData.mode
                        }

                        RowLayout {
                            Layout.alignment: Qt.AlignHCenter
                            spacing: 6

                            Rectangle {
                                Layout.preferredWidth: 14
                                Layout.preferredHeight: 14
                                radius: 7
                                color: "transparent"
                                border.width: 2
                                border.color: themeCol.active ? Theme.accent : Theme.outline
                                Behavior on border.color { ColorAnimation { duration: Theme.animMs } }

                                Rectangle {
                                    anchors.centerIn: parent
                                    width: 6
                                    height: 6
                                    radius: 3
                                    visible: themeCol.active
                                    color: Theme.accent
                                }
                            }
                            Text {
                                text: modelData.label
                                font.pixelSize: 12
                                font.bold: themeCol.active
                                color: themeCol.active ? Theme.text : Theme.subtext
                            }
                        }
                    }
                }
            }

            Text {
                Layout.topMargin: 6
                text: qsTr("Accent colour")
                font.pixelSize: 12
                font.bold: true
                font.letterSpacing: 0.6
                color: Theme.subtext
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Repeater {
                    model: root.accentList
                    delegate: AccentSwatch {
                        required property string modelData
                        chipSize: 34
                        label: modelData
                        colorValue: modelData
                        selected: root.isAccent(modelData)
                        onPicked: Settings.accentColor = modelData
                    }
                }
                Item { Layout.fillWidth: true }
            }

            ToggleRow {
                Layout.topMargin: 6
                title: qsTr("Custom colour")
                description: qsTr("Any hex value, for example #FF7800")

                RowLayout {
                    spacing: 8

                    Rectangle {
                        Layout.preferredWidth: 26
                        Layout.preferredHeight: 26
                        radius: 7
                        border.width: 1
                        border.color: Theme.outline
                        color: root.isHex(customAccentField.text) ? customAccentField.text : "transparent"
                        Behavior on color { ColorAnimation { duration: Theme.animMs } }
                    }

                    QQC.TextField {
                        id: customAccentField
                        Layout.preferredWidth: 112
                        text: root.customAccentDraft
                        onTextChanged: if (text !== root.customAccentDraft)
                                         root.customAccentDraft = text
                        placeholderText: "#RRGGBB"
                        maximumLength: 7
                        font: Theme.mono
                        color: Theme.text
                        selectionColor: Theme.accent
                        background: Rectangle {
                            radius: Theme.radiusSmall
                            color: Theme.panel
                            border.width: 1
                            border.color: customAccentField.activeFocus ? Theme.accent : Theme.outline
                            Behavior on border.color { ColorAnimation { duration: Theme.animMs } }
                        }
                        Keys.onReturnPressed: root.applyAccent(customAccentField.text)
                    }

                    ToolbarButton {
                        text: qsTr("Apply")
                        iconSource: "dialog-ok-apply"
                        onClicked: root.applyAccent(customAccentField.text)
                    }
                }
            }

            ToggleRow {
                title: qsTr("Collapse the sidebar")
                description: qsTr("Start with the navigation rail folded to icons")

                SwitchPill {
                    checked: Settings.sidebarCollapsed
                    onToggled: (on) => {
                        Settings.sidebarCollapsed = on
                        checked = Qt.binding(function () { return Settings.sidebarCollapsed })
                    }
                }
            }

            ToggleRow {
                title: qsTr("Interface animations")
                description: qsTr("Motion across the whole interface, applied at once")

                SwitchPill {
                    checked: Settings.animationsEnabled
                    onToggled: (on) => {
                        Settings.animationsEnabled = on
                        checked = Qt.binding(function () { return Settings.animationsEnabled })
                    }
                }
            }

            ToggleRow {
                title: qsTr("Interface scale")
                description: qsTr("75% – 200% · takes effect after restart")

                RowLayout {
                    spacing: 8

                    Chip {
                        visible: root.scalePending
                        text: qsTr("Pending restart")
                        tint: Theme.warning
                    }
                    SelectField {
                        Layout.preferredWidth: 104
                        model: root.scaleOptions
                        currentValue: String(Settings.uiScale)
                        fallbackLabel: qsTr("%1 %").arg(Settings.uiScale)
                        onPicked: Settings.uiScale = parseInt(value)
                    }
                    ToolbarButton {
                        text: qsTr("Restart now")
                        iconSource: "view-refresh"
                        onClicked: App.restartApplication()
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                text: qsTr("Theme, accent and animations apply immediately.")
                font.pixelSize: 11
                color: Theme.subtext
                wrapMode: Text.WordWrap
            }
        }
    }

    // ==========================================================================
    //  Card 2 — Monitoring
    // ==========================================================================
    Component {
        id: monitoringCard

        Panel {
            title: qsTr("Monitoring")
            iconSource: "preferences-system-symbolic"
            tint: Theme.cpuColor

            ToggleRow {
                title: qsTr("Refresh interval")
                description: qsTr("How often the system readings are polled")

                SelectField {
                    model: root.refreshOptions
                    iconSource: "view-refresh"
                    currentValue: String(Settings.refreshMs)
                    fallbackLabel: qsTr("%1 ms").arg(Settings.refreshMs)
                    onPicked: Settings.refreshMs = parseInt(value)
                }
            }

            ToggleRow {
                title: qsTr("Chart history")
                description: qsTr("How long the charts keep past samples")

                SelectField {
                    model: root.historyOptions
                    iconSource: "office-chart-line"
                    currentValue: String(Settings.historySeconds)
                    fallbackLabel: qsTr("%1 s").arg(Settings.historySeconds)
                    onPicked: Settings.historySeconds = parseInt(value)
                }
            }

            ToggleRow {
                title: qsTr("Temperature unit")
                description: qsTr("Applied to every temperature in the app")

                SelectField {
                    Layout.preferredWidth: 104
                    model: root.tempUnits
                    currentValue: Settings.temperatureUnit
                    fallbackLabel: qsTr("°C")
                    onPicked: Settings.temperatureUnit = value
                }
            }

            ToggleRow {
                title: qsTr("Low resource mode")
                description: qsTr("Slower polling, fewer redraws")

                SwitchPill {
                    checked: Settings.lowResourceMode
                    onToggled: (on) => {
                        Settings.lowResourceMode = on
                        checked = Qt.binding(function () { return Settings.lowResourceMode })
                    }
                }
            }

            ToggleRow {
                title: qsTr("Save history between sessions")
                description: qsTr("Charts resume with the samples from the previous run")

                SwitchPill {
                    checked: Settings.persistHistory
                    onToggled: (on) => {
                        Settings.persistHistory = on
                        checked = Qt.binding(function () { return Settings.persistHistory })
                    }
                }
            }

            Text {
                Layout.topMargin: 8
                text: qsTr("Chart colours")
                font.pixelSize: 12
                font.bold: true
                font.letterSpacing: 0.6
                color: Theme.subtext
                Layout.fillWidth: true
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("Changes apply to the charts immediately")
                font.pixelSize: 11
                color: Theme.subtext
                wrapMode: Text.WordWrap
            }

            GridLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                columns: root.compact ? 2 : 3
                columnSpacing: Theme.gridSpacing
                rowSpacing: 8

                Repeater {
                    model: root.chartKeys
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 8

                        AccentSwatch {
                            chipSize: 26
                            label: modelData.label
                            colorValue: Settings.chartColor(modelData.key)
                            selected: false
                            onPicked: {
                                root.editingKey = modelData.key
                                chartHexField.text = Settings.chartColor(modelData.key)
                                chartColorDialog.open()
                            }
                        }
                        Text {
                            text: modelData.label
                            font.pixelSize: 12
                            color: Theme.text
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }
            }
        }
    }

    // ==========================================================================
    //  Card 3 — Notifications
    // ==========================================================================
    Component {
        id: notificationsCard

        Panel {
            title: qsTr("Notifications")
            iconSource: "preferences-desktop-notification"
            tint: Theme.warning
            headerData: Chip {
                text: qsTr("%1 of %2 enabled").arg(root.alertsEnabled).arg(root.alertRows.length)
                tint: root.alertsEnabled > 0 ? Theme.accent : Theme.subtext
            }

            Repeater {
                model: root.alertRows
                delegate: ToggleRow {
                    required property var modelData
                    title: modelData.title
                    description: modelData.desc

                    ColumnLayout {
                        spacing: 5

                        SwitchPill {
                            Layout.alignment: Qt.AlignRight
                            checked: Settings[modelData.sw]
                            onToggled: (on) => {
                                Settings[modelData.sw] = on
                                checked = Qt.binding(function () { return Settings[modelData.sw] })
                            }
                        }

                        RowLayout {
                            visible: Settings[modelData.sw]
                            Layout.preferredWidth: 214
                            spacing: 8

                            SpinField {
                                from: root.thrMin(modelData)
                                to: root.thrMax(modelData)
                                step: 1
                                suffix: root.thrSuffix(modelData)
                                value: root.thrGet(modelData)
                                onCommitted: {
                                    root.thrSet(modelData, value)
                                    value = Qt.binding(function () { return root.thrGet(modelData) })
                                }
                            }
                            QQC.Slider {
                                Layout.fillWidth: true
                                from: root.thrMin(modelData)
                                to: root.thrMax(modelData)
                                stepSize: 1
                                value: root.thrGet(modelData)
                                onMoved: {
                                    root.thrSet(modelData, Math.round(value))
                                    value = Qt.binding(function () { return root.thrGet(modelData) })
                                }
                            }
                        }
                    }
                }
            }

            ToggleRow {
                Layout.topMargin: 6
                title: qsTr("Repeat protection")
                description: qsTr("Minimum delay between identical alerts")

                SpinField {
                    from: 15
                    to: 3600
                    step: 15
                    suffix: " s"
                    value: Settings.notifyCooldownSec
                    onCommitted: {
                        Settings.notifyCooldownSec = value
                        value = Qt.binding(function () { return Settings.notifyCooldownSec })
                    }
                }
            }

            ToggleRow {
                title: qsTr("Test notification")
                description: qsTr("Sends one alert built from the live readings")

                ToolbarButton {
                    text: qsTr("Send test")
                    iconSource: "preferences-desktop-notification"
                    onClicked: root.reportAlert(Alerts.testNotify())
                }
            }

            Text {
                Layout.fillWidth: true
                Layout.topMargin: 6
                text: qsTr("Alerts are delivered as native KDE Plasma notifications")
                font.pixelSize: 11
                color: Theme.subtext
                wrapMode: Text.WordWrap
            }
        }
    }

    // ==========================================================================
    //  Card 4 — Application behaviour
    // ==========================================================================
    Component {
        id: behaviourCard

        Panel {
            title: qsTr("Application behaviour")
            iconSource: "preferences-system"
            tint: Theme.success

            ToggleRow {
                title: qsTr("Minimise to the system tray")
                description: qsTr("Closing the window keeps the monitor running in the tray")

                SwitchPill {
                    checked: Settings.minimizeToTray
                    onToggled: (on) => {
                        Settings.minimizeToTray = on
                        checked = Qt.binding(function () { return Settings.minimizeToTray })
                    }
                }
            }

            ToggleRow {
                title: qsTr("Start at login")
                description: qsTr("Writes com.mrbrodacz.TaskManager.desktop to ~/.config/autostart")

                SwitchPill {
                    checked: Settings.startOnLogin
                    onToggled: (on) => {
                        // startOnLogin() re-reads the real desktop file, so a
                        // failed write silently leaves the old value in place.
                        Settings.startOnLogin = on
                        checked = Qt.binding(function () { return Settings.startOnLogin })
                        if (Settings.startOnLogin !== on) {
                            toast.show(on
                                ? qsTr("Could not create the autostart entry")
                                : qsTr("Could not remove the autostart entry"), true)
                        }
                    }
                }
            }

            ToggleRow {
                title: qsTr("Remember the last opened tab")
                description: qsTr("The app reopens on the tab you left it on")

                SwitchPill {
                    checked: Settings.rememberLastPage
                    onToggled: (on) => {
                        Settings.rememberLastPage = on
                        checked = Qt.binding(function () { return Settings.rememberLastPage })
                    }
                }
            }

            ToggleRow {
                title: qsTr("Remember the window size and position")
                description: qsTr("Restores the geometry saved on the previous exit")

                SwitchPill {
                    checked: Settings.rememberGeometry
                    onToggled: (on) => {
                        Settings.rememberGeometry = on
                        checked = Qt.binding(function () { return Settings.rememberGeometry })
                    }
                }
            }

            ToggleRow {
                title: qsTr("Start hidden in the tray")
                description: qsTr("No window on launch; open it from the tray icon")

                SwitchPill {
                    checked: Settings.startMinimized
                    onToggled: (on) => {
                        Settings.startMinimized = on
                        checked = Qt.binding(function () { return Settings.startMinimized })
                    }
                }
            }

            ToggleRow {
                Layout.topMargin: 6
                title: qsTr("Language")
                description: Settings.language === "system"
                    ? qsTr("Following the desktop locale (%1) · rebuilt on change").arg(Qt.locale().name)
                    : qsTr("The interface is rebuilt when you change it")

                SelectField {
                    model: root.langOptions
                    iconSource: "preferences-desktop-locale"
                    currentValue: Settings.language
                    fallbackLabel: qsTr("Follow system")
                    onPicked: {
                        if (value === Settings.language)
                            return
                        // main.cpp already connects languageChanged to swap the
                        // catalog and call App.applyLanguage(), which reloads the
                        // QML tree. Writing the property is enough — calling
                        // applyLanguage() here would load a second window.
                        Settings.language = value
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                text: qsTr("Autostart and the tray icon take effect on the next launch.")
                font.pixelSize: 11
                color: Theme.subtext
                wrapMode: Text.WordWrap
            }
        }
    }

    // ==========================================================================
    //  Page actions, dialogs, feedback
    // ==========================================================================
    function reportAlert(err) {
        const e = String(err === undefined || err === null ? "" : err)
        if (e.length > 0)
            toast.show(e, true, "dialog-error")
        else
            toast.show(qsTr("Test notification sent"), false, "dialog-ok-apply")
    }

    function applyAccent(raw) {
        const v = String(raw).trim()
        if (!isHex(v)) {
            toast.show(qsTr("Enter a colour like #FF7800"), true)
            return
        }
        Settings.accentColor = v.toLowerCase()
        toast.show(qsTr("Accent set to %1").arg(v.toLowerCase()), false, "dialog-ok-apply")
    }

    FormDialog {
        id: resetDialog
        parent: root
        titleText: qsTr("Restore defaults")
        bodyText: qsTr("Every setting — appearance, monitoring, alerts, chart colours and application behaviour — returns to its factory value. The autostart entry is left untouched.")
        iconSource: "edit-undo"
        destructive: true
        confirmLabel: qsTr("Restore")

        onConfirm: {
            Settings.resetToDefaults()
            root.customAccentDraft = ""
            resetDialog.close()
            toast.show(qsTr("Settings restored"), false, "configure")
        }
    }

    FormDialog {
        id: chartColorDialog
        parent: root
        titleText: qsTr("Chart colour")
        bodyText: root.editingKey === "" ? "" : root.chartLabel(root.editingKey)
        iconSource: "preferences-desktop-color"
        confirmLabel: qsTr("Save colour")
        formWidth: 360
        initialFocus: chartHexField

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Rectangle {
                Layout.preferredWidth: 34
                Layout.preferredHeight: 34
                radius: Theme.radiusSmall
                border.width: 1
                border.color: Theme.outline
                color: root.isHex(chartHexField.text) ? chartHexField.text : "transparent"
                Behavior on color { ColorAnimation { duration: Theme.animMs } }
            }
            QQC.TextField {
                id: chartHexField
                Layout.fillWidth: true
                placeholderText: "#RRGGBB"
                maximumLength: 7
                font: Theme.mono
                color: Theme.text
                selectionColor: Theme.accent
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: Theme.panel
                    border.width: 1
                    border.color: chartHexField.activeFocus ? Theme.accent : Theme.outline
                    Behavior on border.color { ColorAnimation { duration: Theme.animMs } }
                }
                Keys.onReturnPressed: chartColorDialog.confirm()
            }
        }

        Text {
            Layout.fillWidth: true
            text: qsTr("Changes apply to the charts immediately")
            font.pixelSize: 11
            color: Theme.subtext
            wrapMode: Text.WordWrap
        }

        onConfirm: {
            const v = chartHexField.text.trim()
            if (!root.isHex(v)) {
                toast.show(qsTr("Enter a colour like #FF7800"), true)
                return
            }
            const key = root.editingKey
            Settings.setChartColor(key, v.toLowerCase())
            chartColorDialog.close()
            toast.show(qsTr("%1 chart recoloured").arg(root.chartLabel(key)), false,
                       "dialog-ok-apply")
        }
    }

    Toast {
        id: toast
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 12
        anchors.horizontalCenter: parent.horizontalCenter
    }
}

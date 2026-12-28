import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// Services (systemd units): summary cards that double as state filters, a
// sortable unit table, per-unit management through D-Bus/polkit and a journal
// panel scoped to the selected unit.
//
// Every value on this page comes from ServiceModel / JournalModel. Model methods
// return "" on success and an error string on failure; results always go to the
// shared Toast. No timers are started here beyond Services.autoRefreshMs and
// Journal.follow.
Item {
    id: root

    // ------------------------------------------------------------- page state
    property int selectedIndex: -1
    property string selectedName: ""
    property int pendingIndex: -1
    property string pendingAction: ""
    readonly property var det: Services.details

    // Main.qml keeps every visited page alive (Loader active: seenPages), so the
    // polling interval must follow visibility or the systemd ListUnits + per-unit
    // GetAll cycle runs for the whole app session, tray-hidden included.
    property int wantedRefreshMs: 5000
    readonly property bool pollingWanted: visible && (!!window && window.visible)
    onPollingWantedChanged: {
        Services.autoRefreshMs = pollingWanted ? root.wantedRefreshMs : 0
        if (pollingWanted) Services.refresh()
    }

    // verification aid: MTM_SHOT_SELECT=N preselects row N for an offscreen grab
    property int shotSelect: parseInt(App.env("MTM_SHOT_SELECT") || "-1")
    Timer {
        running: root.shotSelect >= 0
        interval: 5000
        onTriggered: root.selectUnit(root.shotSelect)
    }


    // ------------------------------------------------------------ table specs
    readonly property var columns: [
        { key: "name",      label: qsTr("Unit"),        weight: 2.6, minWidth: 190 },
        { key: "",          label: qsTr("Description"), weight: 2.2, minWidth: 150 },
        { key: "status",    label: qsTr("State"),       weight: 1.4, minWidth: 130 },
        { key: "autostart", label: qsTr("Autostart"),   weight: 0.8, minWidth: 92 },
        { key: "pid",       label: "PID",               weight: 0.6, minWidth: 64,  align: "right" },
        { key: "",          label: qsTr("Scope"),       weight: 0.9, minWidth: 92 }
    ]
    readonly property int cellMargin: 12
    readonly property int rowHeight: 46
    readonly property real totalWeight: {
        let sum = 0
        for (const c of columns) sum += (c.weight || 1)
        return sum > 0 ? sum : 1
    }
    // Width where every column reaches its own minimum: narrower panels scroll
    // horizontally instead of squeezing cells out of the header grid.
    readonly property int tableContentWidth: {
        let sum = 2 * cellMargin
        for (const c of columns) sum += (c.minWidth || 60)
        return sum
    }
    // Mirrors TableHead.qml: same base width, same weights, same spacing (12)
    // and the same minimums, so every row lands exactly under its column.
    function cellW(weight, minW) {
        return Math.max(minW, (unitList.width - 2 * root.cellMargin) * weight / root.totalWeight)
    }

    // ------------------------------------------------------------- option sets
    readonly property var stateOptions: [
        { value: "",         label: qsTr("All states") },
        { value: "active",   label: qsTr("Active") },
        { value: "inactive", label: qsTr("Inactive") },
        { value: "failed",   label: qsTr("Failed") }
    ]
    readonly property var scopeOptions: [
        { value: "system", label: qsTr("System", "unit scope tab") },
        { value: "user",   label: qsTr("User", "unit scope tab") }
    ]
    readonly property var intervalOptions: [
        { value: "0",     label: qsTr("Off") },
        { value: "1000",  label: qsTr("1 s") },
        { value: "2000",  label: qsTr("2 s") },
        { value: "5000",  label: qsTr("5 s") },
        { value: "10000", label: qsTr("10 s") }
    ]
    readonly property var prioOptions: [
        { value: "",  label: qsTr("All levels") },
        { value: "3", label: qsTr("Errors") },
        { value: "4", label: qsTr("Warnings") },
        { value: "6", label: qsTr("Info") }
    ]
    readonly property string scopeLabel: Services.scope === "user" ? qsTr("User") : qsTr("System")
    readonly property int cardHeight: Math.max(allCard.implicitHeight, activeCard.implicitHeight,
                                               inactiveCard.implicitHeight, failedCard.implicitHeight) + 8

    // -------------------------------------------------------------- formatting
    function stateColor(a) {
        if (a === "active") return Theme.success
        if (a === "reloading" || a === "activating") return Theme.warning
        if (a === "failed") return Theme.danger
        return Theme.subtext
    }
    function stateText(a, sub) {
        let t = ""
        if (a === "active") t = qsTr("Active")
        else if (a === "reloading") t = qsTr("Reloading")
        else if (a === "activating") t = qsTr("Activating")
        else if (a === "deactivating") t = qsTr("Deactivating")
        else if (a === "failed") t = qsTr("Failed")
        else if (a === "inactive") t = qsTr("Inactive")
        else t = (a && a.length > 0) ? a : qsTr("Unknown")
        return (sub && sub.length > 0) ? qsTr("%1 (%2)").arg(t).arg(sub) : t
    }
    function unitFileText(u) {
        if (!u || String(u).length === 0) return "—"
        switch (String(u)) {
        case "enabled":           return qsTr("Enabled")
        case "disabled":          return qsTr("Disabled")
        case "static":            return qsTr("Static")
        case "masked":            return qsTr("Masked")
        case "generated":         return qsTr("Generated")
        case "generated-enabled": return qsTr("Generated + enabled")
        case "alias":             return qsTr("Alias")
        case "link-enabled":      return qsTr("Linked on")
        case "link-disabled":     return qsTr("Linked off")
        default:                  return String(u)
        }
    }
    function unitFileColor(u) {
        if (u === "enabled" || u === "link-enabled" || u === "generated-enabled") return Theme.success
        if (u === "masked") return Theme.danger
        return Theme.subtext
    }
    // The table shows a short yes/no column; the details panel keeps the full
    // systemd unit-file state, which distinguishes static, masked, generated…
    function autostartYes(u) {
        const s = String(u || "")
        return s === "enabled" || s === "link-enabled" || s === "generated-enabled"
    }
    // The design highlights the selected unit in blue, unlike the orange
    // selection used on the autostart page.
    readonly property color selectionFill: Theme.dark ? "#12508C" : "#D8E9FB"
    readonly property color selectionEdge: Theme.dark ? "#2C79C9" : "#9CC6EE"
    function unitIcon(name) {
        const n = String(name || "").toLowerCase()
        if (n.startsWith("networkmanager") || n.startsWith("systemd-networkd")
            || n.startsWith("wpa_supplicant")) return "network-wired"
        if (n.startsWith("bluetooth")) return "btusb"
        if (n.startsWith("cups") || n.startsWith("printer") || n.startsWith("avahi")) return "printer"
        if (n.startsWith("firewalld") || n.startsWith("nftables") || n.startsWith("iptables")
            || n.startsWith("secureboot")) return "security-good"
        if (n.startsWith("sshd")) return "utilities-terminal"
        if (n.startsWith("pipewire") || n.startsWith("wireplumber") || n.startsWith("pulse")) return "audio-volume-high"
        if (n.startsWith("cron") || n.startsWith("atd") || n.startsWith("systemd-timer")) return "clock"
        if (n.startsWith("docker") || n.startsWith("podman") || n.startsWith("container")) return "container"
        if (n.startsWith("cronie") || n.startsWith("dbus")) return "system-run"
        if (n.startsWith("getty") || n.startsWith("console")) return "utilities-terminal"
        if (n.startsWith("upower") || n.startsWith("power")) return "battery"
        return "system-run"
    }
    function pidText(p) { return p > 0 ? String(p) : "—" }
    function memText(m) { return m > 0 ? App.fmtBytes(m) : "—" }
    function upText(s) { return s >= 0 ? App.fmtDuration(s) : "—" }
    function pct(v) { return Services.count > 0 ? v * 100.0 / Services.count : 0 }
    function actionLabel(a) {
        if (a === "start") return qsTr("Start")
        if (a === "stop") return qsTr("Stop")
        if (a === "restart") return qsTr("Restart")
        if (a === "enable") return qsTr("Enable autostart")
        return qsTr("Disable autostart")
    }

    // -------------------------------------------------------------- selection
    // Selection is tracked by unit name, not by row index: a refresh rebuilds and
    // re-sorts the view, so indexes move while the unit stays the same.
    function selectUnit(i) {        if (i < 0 || i >= Services.count) { root.selectedIndex = -1; return }
        const name = Services.nameAt(i)
        if (name.length === 0) { root.selectedIndex = -1; return }
        root.selectedIndex = i
        root.selectedName = name
        Services.loadDetails(i)
        applyJournalUnit()
        unitList.positionViewAtIndex(i, ListView.Contain)
    }
    function resolveSelection() {
        if (root.selectedName.length === 0) { root.selectedIndex = -1; return }
        let idx = -1
        for (let i = 0; i < Services.count; ++i) {
            if (Services.nameAt(i) === root.selectedName) { idx = i; break }
        }
        root.selectedIndex = idx
        if (idx >= 0) Services.loadDetails(idx)
    }
    function moveSelection(delta) {
        if (Services.count === 0) return
        let i = root.selectedIndex < 0 ? (delta > 0 ? 0 : Services.count - 1) : root.selectedIndex + delta
        i = Math.max(0, Math.min(Services.count - 1, i))
        selectUnit(i)
    }
    function applyJournalUnit() {
        Journal.unit = root.selectedName
        Journal.userOnly = Services.scope === "user"
        Journal.reload()
    }
    function requestSort(key) {
        const modelKey = key === "name" ? "" : key
        if (Services.sortKey === modelKey) {
            Services.sortAscending = !Services.sortAscending
        } else {
            Services.sortKey = modelKey
            Services.sortAscending = true
        }
    }

    // ---------------------------------------------------------------- actions
    // start/stop/restart/enable/disable dispatch asynchronously: the returned
    // string only reports a bad row, the D-Bus result arrives via
    // Services.operationFinished.
    function runAction(i, action) {
        if (i < 0) return
        const name = Services.nameAt(i)
        let err = ""
        if (action === "start") err = Services.start(i)
        else if (action === "stop") err = Services.stop(i)
        else if (action === "restart") err = Services.restart(i)
        else if (action === "enable") err = Services.enable(i)
        else if (action === "disable") err = Services.disable(i)
        if (err !== undefined && err !== null && String(err).length > 0)
            toast.show(qsTr("%1: %2").arg(name).arg(String(err)), true, "dialog-error")
        else
            toast.show(qsTr("%1 requested for %2").arg(root.actionLabel(action)).arg(name),
                       false, "dialog-ok-apply")
    }
    function needsConfirm(i, action) {
        if (Services.isCritical(i)) return true
        return Services.scope === "system"
               && (action === "stop" || action === "disable" || action === "restart")
    }
    function askOrRun(i, action) {
        if (i < 0) return
        if (needsConfirm(i, action)) {
            root.pendingIndex = i
            root.pendingAction = action
            confirmDialog.open()
        } else {
            runAction(i, action)
        }
    }
    function confirmTitle() {
        const name = root.pendingIndex >= 0 ? Services.nameAt(root.pendingIndex) : ""
        if (root.pendingAction === "stop") return qsTr("Stop %1?").arg(name)
        if (root.pendingAction === "restart") return qsTr("Restart %1?").arg(name)
        if (root.pendingAction === "disable") return qsTr("Disable autostart for %1?").arg(name)
        if (root.pendingAction === "start") return qsTr("Start %1?").arg(name)
        return qsTr("Enable autostart for %1?").arg(name)
    }
    function confirmBody() {
        let body = ""
        if (root.pendingAction === "stop") body = qsTr("Units that depend on it may fail or stop as well.")
        else if (root.pendingAction === "restart") body = qsTr("The unit is restarted; clients may notice a short interruption.")
        else if (root.pendingAction === "disable") body = qsTr("The unit will no longer start automatically at boot.")
        else if (root.pendingAction === "start") body = qsTr("The unit will be started immediately.")
        else body = qsTr("The unit will start automatically at boot.")
        if (Services.scope === "system")
            body = qsTr("%1 System scope: polkit will ask the desktop agent for authorisation.").arg(body)
        if (root.pendingIndex >= 0 && Services.isCritical(root.pendingIndex))
            body = qsTr("%1 This unit is marked as critical to the desktop.").arg(body)
        return body
    }

    // ---------------------------------------------------------------- journal
    // App.copyToClipboard is the real C++ clipboard bridge ("" means success).
    function copyJournal() {
        const dump = String(Journal.allText())
        if (dump.length === 0) {
            toast.show(qsTr("Nothing to copy — the journal list is empty."), true, "dialog-warning")
            return
        }
        const err = String(App.copyToClipboard(dump))
        if (err.length > 0) {
            toast.show(err, true, "dialog-error")
            return
        }
        toast.show(qsTr("%1 lines copied to the clipboard.").arg(Journal.count),
                   false, "edit-copy")
    }
    function exportJournal() {
        const dest = App.documentsPath() + "/mrbrodacz-journal.log"
        const err = String(Journal.exportToFile(dest))
        if (err.length > 0)
            toast.show(qsTr("Export failed: %1").arg(err), true, "dialog-error")
        else
            toast.show(qsTr("Journal written to %1").arg(dest), false, "document-save")
    }
    function prioColor(p) {
        if (p <= 3) return Theme.danger
        if (p === 4) return Theme.warning
        return Theme.subtext
    }

    // ------------------------------------------------------------ wiring/init
    // One-shot debounce: Journal.reload() runs journalctl, so it must not fire
    // on every keystroke in the text filter.
    Timer {
        id: grepTimer
        interval: 450
        onTriggered: {
            Journal.grep = grepBox.text
            Journal.reload()
        }
    }

    Connections {
        target: Services
        function onOperationFinished(ok, message) {
            toast.show(String(message), !ok, ok ? "dialog-ok-apply" : "dialog-error")
        }
        // A refresh rebuilds the model and clears the details snapshot, so the
        // selection has to be re-resolved on every reset — count alone often
        // stays identical, which used to leave the action buttons dead.
        function onModelReset() { root.resolveSelection() }
        function onScopeChanged() {
            root.selectedIndex = -1
            root.selectedName = ""
            root.applyJournalUnit()
        }
    }

    Connections {
        target: Journal
        function onRowAppended() {
            if (Journal.follow && journalList.atYEnd)
                journalList.positionViewAtEnd()
        }
        function onLoaded() {
            const e = String(Journal.lastError)
            if (e.length > 0) toast.show(e, true, "dialog-error")
        }
    }

    // ------------------------------------------------------------------ layout
    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.pageMargin
        anchors.rightMargin: Theme.pageMargin
        anchors.topMargin: Theme.pageMargin
        anchors.bottomMargin: 12
        spacing: Theme.gridSpacing

        PageHeader {
            title: qsTr("System services")
            subtitle: qsTr("Fedora 45 · KDE Plasma")
            actionsData: [intervalSelect, searchBox, refreshButton]
        }

        // the design puts the polling interval and the search box in the header
        SelectField {
            id: intervalSelect
            Layout.preferredWidth: 118
            iconSource: "view-refresh"
            model: root.intervalOptions
            currentValue: String(root.wantedRefreshMs)
            fallbackLabel: qsTr("Off")
            onPicked: (value) => {
                root.wantedRefreshMs = parseInt(value)
                Services.autoRefreshMs = root.pollingWanted ? root.wantedRefreshMs : 0
            }
        }
        SearchField {
            id: searchBox
            Layout.preferredWidth: 300
            Layout.minimumWidth: 160
            placeholder: qsTr("Search units…")
            Component.onCompleted: text = Services.filterText
            onTextChanged: Services.filterText = text
        }
        ToolbarButton {
            id: refreshButton
            iconSource: "view-refresh"
            enabled: !Services.busy
            onClicked: Services.refresh()
        }

        // ---- summary cards: click sets the state filter ----------------------
        RowLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 320
            Layout.preferredHeight: root.cardHeight
            spacing: Theme.gridSpacing

            Rectangle {
                Layout.fillWidth: true
                Layout.minimumWidth: 130
                Layout.preferredHeight: root.cardHeight
                radius: Theme.radius + 4
                color: "transparent"
                border.width: Services.stateFilter === "" ? 2 : 1
                border.color: Services.stateFilter === "" ? Theme.accent : "transparent"
                Behavior on border.color { ColorAnimation { duration: Theme.animMs } }

                SummaryCard {
                    id: allCard
                    anchors.fill: parent
                    anchors.margins: 4
                    title: qsTr("All units")
                    iconSource: "system-run"
                    tint: Theme.text
                    valueText: String(Services.count)
                    subText: qsTr("in %1 scope").arg(root.scopeLabel)
                    onClicked: Services.stateFilter = ""
                }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.minimumWidth: 130
                Layout.preferredHeight: root.cardHeight
                radius: Theme.radius + 4
                color: "transparent"
                border.width: Services.stateFilter === "active" ? 2 : 1
                border.color: Services.stateFilter === "active" ? Theme.accent : "transparent"
                Behavior on border.color { ColorAnimation { duration: Theme.animMs } }

                SummaryCard {
                    id: activeCard
                    anchors.fill: parent
                    anchors.margins: 4
                    title: qsTr("Active")
                    iconSource: "media-playback-start"
                    tint: Theme.success
                    valueText: String(Services.activeCount)
                    subText: qsTr("%1 of %2").arg(Services.activeCount).arg(Services.count)
                    progress: root.pct(Services.activeCount)
                    onClicked: Services.stateFilter = "active"
                }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.minimumWidth: 130
                Layout.preferredHeight: root.cardHeight
                radius: Theme.radius + 4
                color: "transparent"
                border.width: Services.stateFilter === "inactive" ? 2 : 1
                border.color: Services.stateFilter === "inactive" ? Theme.accent : "transparent"
                Behavior on border.color { ColorAnimation { duration: Theme.animMs } }

                SummaryCard {
                    id: inactiveCard
                    anchors.fill: parent
                    anchors.margins: 4
                    title: qsTr("Inactive")
                    iconSource: "media-playback-stop"
                    tint: Theme.subtext
                    valueText: String(Services.inactiveCount)
                    subText: qsTr("%1 of %2").arg(Services.inactiveCount).arg(Services.count)
                    progress: root.pct(Services.inactiveCount)
                    onClicked: Services.stateFilter = "inactive"
                }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.minimumWidth: 130
                Layout.preferredHeight: root.cardHeight
                radius: Theme.radius + 4
                color: "transparent"
                border.width: Services.stateFilter === "failed" ? 2 : 1
                border.color: Services.stateFilter === "failed" ? Theme.accent : "transparent"
                Behavior on border.color { ColorAnimation { duration: Theme.animMs } }

                SummaryCard {
                    id: failedCard
                    anchors.fill: parent
                    anchors.margins: 4
                    title: qsTr("Failed")
                    iconSource: "dialog-warning"
                    tint: Theme.danger
                    valueText: String(Services.failedCount)
                    subText: qsTr("%1 of %2").arg(Services.failedCount).arg(Services.count)
                    progress: root.pct(Services.failedCount)
                    onClicked: Services.stateFilter = "failed"
                }
            }
        }

        // ---- scope tabs on the left, state filter on the right ----------------
        RowLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 320
            spacing: 10

            SegmentedTabs {
                id: scopeTabs
                options: root.scopeOptions
                currentValue: Services.scope
                onPicked: (value) => { if (Services.scope !== value) Services.scope = value }
            }
            Item { Layout.fillWidth: true }
            QQC.BusyIndicator {
                visible: Services.busy
                running: Services.busy
                Layout.preferredWidth: 18
                Layout.preferredHeight: 18
            }
            Text {
                text: qsTr("State:")
                font.pixelSize: 12
                color: Theme.subtext
            }
            SelectField {
                id: stateSelect
                Layout.preferredWidth: 172
                iconSource: "view-filter"
                model: root.stateOptions
                currentValue: Services.stateFilter
                fallbackLabel: qsTr("All states")
                onPicked: (value) => Services.stateFilter = value
            }
        }

        // ---- unit table, full width ------------------------------------------
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 320
            spacing: Theme.gridSpacing

            Panel {
                id: tablePanel
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 300
                Layout.minimumHeight: 220
                title: qsTr("Services (systemd units)")
                iconSource: "system-run"
                clip: true
                headerData: [unitCountLabel]

                Text {
                    id: unitCountLabel
                    text: qsTr("%1 shown").arg(Services.count)
                    font.pixelSize: 11
                    color: Theme.subtext
                }

                QQC.ScrollView {
                    id: tableScroll
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 150
                    clip: true
                    contentWidth: Math.max(tableScroll.availableWidth, root.tableContentWidth)
                    contentHeight: Math.max(tableScroll.availableHeight, 180)

                    ColumnLayout {
                        id: tableColumn
                        width: tableScroll.contentWidth
                        height: tableScroll.contentHeight
                        spacing: 0

                        TableHead {
                            id: head
                            Layout.preferredWidth: tableColumn.width
                            Layout.preferredHeight: 34
                            Layout.leftMargin: root.cellMargin
                            Layout.rightMargin: root.cellMargin
                            columns: root.columns
                            cellHeight: 34
                            sortKey: Services.sortKey === "" ? "name" : Services.sortKey
                            sortAscending: Services.sortAscending
                            onSortRequested: (key) => root.requestSort(key)
                        }

                        ListView {
                            id: unitList
                            Layout.preferredWidth: tableColumn.width
                            Layout.preferredHeight: Math.max(120, tableColumn.height - head.height - 4)
                            Layout.topMargin: 4
                            model: Services
                            spacing: 0
                            clip: true
                            reuseItems: true
                            boundsBehavior: Flickable.StopAtBounds
                            activeFocusOnTab: true
                            keyNavigationEnabled: true
                            QQC.ScrollBar.vertical: QQC.ScrollBar {}
                            Keys.onDownPressed: root.moveSelection(1)
                            Keys.onUpPressed: root.moveSelection(-1)
                            Keys.onPressed: (event) => {
                                if (event.key === Qt.Key_Home) {
                                    root.selectUnit(0)
                                    event.accepted = true
                                } else if (event.key === Qt.Key_End) {
                                    root.selectUnit(Services.count - 1)
                                    event.accepted = true
                                }
                            }

                            delegate: Item {
                                id: row
                                required property int index
                                required property string name
                                required property string description
                                required property string active
                                required property string sub
                                required property string unitFile
                                required property int pid
                                required property real memory
                                required property real uptimeSec
                                readonly property bool selected: index === root.selectedIndex

                                width: unitList.width
                                height: root.rowHeight

                                Rectangle {
                                    anchors { fill: parent; leftMargin: 6; rightMargin: 6 }
                                    radius: 6
                                    color: row.selected ? root.selectionFill
                                           : (rowArea.containsMouse ? Theme.cardHover : "transparent")
                                    border.width: row.selected ? 1 : 0
                                    border.color: root.selectionEdge
                                    Behavior on color { ColorAnimation { duration: Theme.animMs } }
                                }

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: root.cellMargin + 6
                                    anchors.rightMargin: root.cellMargin + 6
                                    spacing: 12

                                    RowLayout {
                                        Layout.fillWidth: true
                                        Layout.preferredWidth: root.cellW(2.6, 190)
                                        Layout.minimumWidth: 190
                                        spacing: 8
                                        Kirigami.Icon {
                                            source: root.unitIcon(row.name)
                                            fallback: "system-run"
                                            isMask: true
                                            color: row.selected ? Theme.text : Theme.subtext
                                            Layout.preferredWidth: 16
                                            Layout.preferredHeight: 16
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            text: row.name
                                            font.pixelSize: 13
                                            font.weight: Font.Medium
                                            color: Theme.text
                                            elide: Text.ElideMiddle
                                        }
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        Layout.preferredWidth: root.cellW(2.2, 150)
                                        Layout.minimumWidth: 150
                                        text: row.description && row.description.length > 0
                                              ? row.description : "—"
                                        font.pixelSize: 12
                                        color: row.selected ? Theme.text : Theme.subtext
                                        elide: Text.ElideRight
                                    }
                                    StatusDot {
                                        Layout.fillWidth: true
                                        Layout.preferredWidth: root.cellW(1.4, 130)
                                        Layout.minimumWidth: 130
                                        tint: root.stateColor(row.active)
                                        text: root.stateText(row.active, row.sub)
                                        pulse: row.active === "reloading"
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        Layout.preferredWidth: root.cellW(0.8, 92)
                                        Layout.minimumWidth: 92
                                        text: root.autostartYes(row.unitFile) ? qsTr("Yes") : qsTr("No")
                                        font.pixelSize: 12
                                        color: row.selected ? Theme.text
                                               : (root.autostartYes(row.unitFile) ? Theme.text : Theme.subtext)
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        Layout.preferredWidth: root.cellW(0.6, 64)
                                        Layout.minimumWidth: 64
                                        horizontalAlignment: Text.AlignRight
                                        text: root.pidText(row.pid)
                                        font: Theme.mono
                                        color: row.pid > 0 ? Theme.text : Theme.subtext
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        Layout.preferredWidth: root.cellW(0.9, 92)
                                        Layout.minimumWidth: 92
                                        text: Services.scope
                                        font.pixelSize: 12
                                        color: row.selected ? Theme.text : Theme.subtext
                                    }
                                }

                                Rectangle {
                                    anchors.bottom: parent.bottom
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    height: 1
                                    color: Theme.outline
                                }

                                MouseArea {
                                    id: rowArea
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.selectUnit(row.index)
                                }
                            }
                        }
                    }
                }

                RowLayout {
                    visible: Services.busy
                    Layout.fillWidth: true
                    Layout.preferredHeight: 20
                    spacing: 8
                    QQC.BusyIndicator {
                        Layout.preferredWidth: 16
                        Layout.preferredHeight: 16
                    }
                    Text { text: qsTr("Reading systemd…"); color: Theme.subtext; font.pixelSize: 11 }
                }
                Text {
                    visible: unitList.count === 0 && !Services.busy
                    Layout.fillWidth: true
                    Layout.preferredHeight: 26
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("No units match the current filters.")
                    color: Theme.subtext
                    font.pixelSize: 12
                }
            }

            // ---- the design puts the unit actions in the details panel header ----
            Panel {
                id: detailsPanel
                Layout.fillWidth: true
                Layout.preferredHeight: 380
                Layout.minimumHeight: 300
                title: root.selectedName.length > 0
                       ? qsTr("Service details: %1").arg(root.selectedName)
                       : qsTr("Service details")
                iconSource: "system-run"
                headerData: [startBtn, stopBtn, restartBtn]
                clip: true

                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 296
                    spacing: Theme.gridSpacing

                    // properties box: scrolls when the panel is shorter than the rows
                    Rectangle {
                        Layout.fillHeight: true
                        Layout.preferredWidth: 470
                        Layout.minimumWidth: 300
                        radius: Theme.radius
                        color: Theme.panel
                        border.width: 1
                        border.color: Theme.outline
                        clip: true

                        ColumnLayout {
                            anchors { fill: parent; margins: 12 }
                            spacing: 8
                            visible: root.selectedIndex < 0 || !root.det || !root.det.name
                            Layout.fillWidth: true

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                Kirigami.Icon {
                                    source: "document-properties"
                                    fallback: "document-properties"
                                    isMask: true
                                    color: Theme.subtext
                                    Layout.preferredWidth: 22
                                    Layout.preferredHeight: 22
                                }
                                Text {
                                    text: qsTr("Select a unit to see its properties.")
                                    font.pixelSize: 12
                                    color: Theme.subtext
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                            }
                            Text {
                                Layout.fillWidth: true
                                text: qsTr("The journal beside then shows only this unit’s entries.")
                                font.pixelSize: 11
                                color: Theme.subtext
                                wrapMode: Text.WordWrap
                            }
                        }


                        Flickable {
                            anchors.fill: parent
                            anchors.margins: 12
                            contentHeight: fieldsCol.implicitHeight
                            boundsBehavior: Flickable.StopAtBounds

                            ColumnLayout {
                                id: fieldsCol
                                width: parent.width
                                spacing: 6
                                visible: root.selectedIndex >= 0 && !!root.det && !!root.det.name

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10
                                    Text {
                                        Layout.preferredWidth: 120
                                        text: qsTr("State:")
                                        font.pixelSize: 12
                                        color: Theme.subtext
                                    }
                                    StatusDot {
                                        Layout.fillWidth: true
                                        tint: root.stateColor(root.det ? root.det.active : "")
                                        text: root.stateText(root.det ? root.det.active : "",
                                                             root.det ? root.det.sub : "")
                                    }
                                    Badge {
                                        visible: !!root.det && root.det.critical === true
                                        text: qsTr("critical")
                                        tint: Theme.danger
                                    }
                                }
                                InfoRow {
                                    label: qsTr("Description:")
                                    value: root.det && root.det.description ? root.det.description : "—"
                                }
                                InfoRow {
                                    label: qsTr("Unit:")
                                    value: (root.det ? root.det.name : "") || "—"
                                }
                                InfoRow {
                                    label: qsTr("Scope:")
                                    value: (root.det ? root.det.scope : "") || Services.scope
                                }
                                InfoRow {
                                    label: qsTr("Unit file:")
                                    value: (root.det ? root.det.fragment : "") || "—"
                                }
                                InfoRow {
                                    label: qsTr("Load state:")
                                    value: (root.det ? root.det.load : "") || "—"
                                }
                                InfoRow {
                                    label: qsTr("Autostart:")
                                    value: root.unitFileText(root.det ? root.det.unitFile : "")
                                    valueColor: root.unitFileColor(root.det ? root.det.unitFile : "")
                                }
                                InfoRow {
                                    label: qsTr("Main PID:")
                                    value: root.pidText(root.det ? root.det.pid : 0)
                                }
                                InfoRow {
                                    label: qsTr("Uptime:")
                                    value: root.upText(root.det ? root.det.uptimeSec : -1)
                                }
                                InfoRow {
                                    label: qsTr("Memory (RSS):")
                                    value: root.memText(root.det ? root.det.memory : -1)
                                }
                                // Services.details carries exactly: name, scope, type,
                                // description, active, sub, load, unitFile, fragment, pid,
                                // memory, uptimeSec, canStart, canStop, critical.

                                Item { Layout.preferredHeight: 2 }

                                Flow {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    ToolbarButton {
                                        id: enableBtn
                                        text: qsTr("Enable autostart")
                                        iconSource: "kt-start"
                                        enabled: !Services.busy && root.selectedIndex >= 0
                                                 && !!root.det && root.det.unitFile !== "enabled"
                                        onClicked: root.askOrRun(root.selectedIndex, "enable")
                                    }
                                    ToolbarButton {
                                        id: disableBtn
                                        text: qsTr("Disable autostart")
                                        iconSource: "kt-stop"
                                        destructive: true
                                        enabled: !Services.busy && root.selectedIndex >= 0
                                                 && !!root.det && root.det.unitFile === "enabled"
                                        onClicked: root.askOrRun(root.selectedIndex, "disable")
                                    }
                                }
                            }
                        }
                    }

                    Panel {
                        id: journalPanel
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 200
                        Layout.preferredHeight: 300
                        title: qsTr("System journal (journald) — latest entries")
                        iconSource: "text-x-generic"
                        tint: Theme.subtext
                        clip: true
                        headerData: [followLabel, followPill, prioSelect]

                        Text {
                            id: followLabel
                            text: qsTr("Live")
                            font.pixelSize: 11
                            color: Journal.follow ? Theme.success : Theme.subtext
                        }
                        SwitchPill {
                            id: followPill
                            Layout.preferredWidth: 40
                            Layout.preferredHeight: 22
                            trackWidth: 40
                            trackHeight: 22
                            checked: Journal.follow
                            onToggled: (on) => Journal.follow = on
                        }
                        SelectField {
                            id: prioSelect
                            Layout.preferredWidth: 110
                            model: root.prioOptions
                            currentValue: Journal.priority
                            fallbackLabel: qsTr("All levels")
                            onPicked: (value) => {
                                Journal.priority = value
                                Journal.reload()
                            }
                        }

                        ColumnLayout {
                            spacing: 8

                            SearchField {
                                id: grepBox
                                Layout.fillWidth: true
                                placeholder: qsTr("Filter journal text…")
                                Component.onCompleted: text = Journal.grep
                                onTextChanged: grepTimer.restart()
                            }

                            Flow {
                                Layout.fillWidth: true
                                spacing: 8

                                ToolbarButton {
                                    text: qsTr("Copy")
                                    iconSource: "edit-copy"
                                    enabled: Journal.count > 0
                                    onClicked: root.copyJournal()
                                }
                                ToolbarButton {
                                    text: qsTr("Export")
                                    iconSource: "document-save"
                                    enabled: Journal.count > 0 && !Journal.busy
                                    onClicked: root.exportJournal()
                                }
                                ToolbarButton {
                                    text: qsTr("Newest")
                                    iconSource: "arrow-down"
                                    enabled: journalList.count > 0
                                    onClicked: journalList.positionViewAtEnd()
                                }
                            }

                            Text {
                                visible: root.selectedName.length > 0
                                Layout.fillWidth: true
                                text: qsTr("Filtered to %1 · %2 entries").arg(root.selectedName).arg(Journal.count)
                                font.pixelSize: 11
                                color: Theme.subtext
                                elide: Text.ElideMiddle
                            }

                            QQC.ScrollView {
                                id: journalScroll
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                Layout.minimumHeight: 110
                                clip: true
                                contentWidth: journalScroll.availableWidth
                                contentHeight: Math.max(journalScroll.availableHeight, 110)

                                ListView {
                                    id: journalList
                                    width: journalScroll.contentWidth
                                    height: journalScroll.contentHeight
                                    model: Journal
                                    spacing: 0
                                    clip: true
                                    reuseItems: true
                                    boundsBehavior: Flickable.StopAtBounds
                                    activeFocusOnTab: true
                                    keyNavigationEnabled: true
                                    QQC.ScrollBar.vertical: QQC.ScrollBar {}

                                    delegate: Rectangle {
                                        required property int index
                                        required property string time
                                        required property int priority
                                        required property string priorityName
                                        required property string unit
                                        required property string message
                                        width: journalList.width
                                        height: jRow.implicitHeight + 8
                                        color: index % 2 === 1 ? Theme.panel : "transparent"

                                        RowLayout {
                                            id: jRow
                                            anchors.fill: parent
                                            anchors.leftMargin: 8
                                            anchors.rightMargin: 8
                                            spacing: 7

                                            Text {
                                                text: time
                                                font: Qt.font({ family: "monospace", pixelSize: 10 })
                                                color: Theme.subtext
                                                Layout.alignment: Qt.AlignTop
                                            }
                                            Rectangle {
                                                Layout.alignment: Qt.AlignTop
                                                Layout.preferredWidth: 44
                                                Layout.preferredHeight: 16
                                                radius: 8
                                                color: Qt.alpha(root.prioColor(priority), 0.16)
                                                border.width: 1
                                                border.color: Qt.alpha(root.prioColor(priority), 0.45)
                                                Text {
                                                    anchors.centerIn: parent
                                                    text: priorityName
                                                    font.pixelSize: 9
                                                    font.bold: true
                                                    color: root.prioColor(priority)
                                                }
                                            }
                                            Text {
                                                visible: unit && unit.length > 0
                                                text: unit
                                                font.pixelSize: 10
                                                color: Theme.accent
                                                elide: Text.ElideRight
                                                Layout.maximumWidth: 110
                                                Layout.alignment: Qt.AlignTop
                                            }
                                            Text {
                                                Layout.fillWidth: true
                                                text: message
                                                font: Qt.font({ family: "monospace", pixelSize: 11 })
                                                color: priority <= 3 ? Theme.danger : Theme.text
                                                wrapMode: Text.Wrap
                                                elide: Text.ElideRight
                                                maximumLineCount: 3
                                            }
                                        }
                                    }
                                }
                            }

                            RowLayout {
                                visible: Journal.busy
                                Layout.fillWidth: true
                                Layout.preferredHeight: 20
                                spacing: 8
                                QQC.BusyIndicator {
                                    Layout.preferredWidth: 16
                                    Layout.preferredHeight: 16
                                }
                                Text { text: qsTr("Reading journal…"); color: Theme.subtext; font.pixelSize: 11 }
                            }
                            Text {
                                visible: journalList.count === 0 && !Journal.busy
                                Layout.fillWidth: true
                                Layout.preferredHeight: 34
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                text: qsTr("No journal entries for these filters.")
                                color: Theme.subtext
                                font.pixelSize: 11
                                wrapMode: Text.WordWrap
                            }
                        }
                    }
                }

                // the lifecycle buttons live in the panel header, as designed
                ToolbarButton {
                    id: startBtn
                    text: qsTr("Start")
                    iconSource: "media-playback-start"
                    primary: true
                    enabled: !Services.busy && root.selectedIndex >= 0
                             && !!root.det && root.det.canStart === true
                    onClicked: root.askOrRun(root.selectedIndex, "start")
                }
                ToolbarButton {
                    id: stopBtn
                    text: qsTr("Stop")
                    iconSource: "media-playback-stop"
                    destructive: true
                    enabled: !Services.busy && root.selectedIndex >= 0
                             && !!root.det && root.det.canStop === true
                    onClicked: root.askOrRun(root.selectedIndex, "stop")
                }
                ToolbarButton {
                    id: restartBtn
                    text: qsTr("Restart")
                    iconSource: "view-refresh"
                    // canStart and canStop are mutually exclusive, so restart follows
                    // "unit exists, is not masked, and can be either state".
                    enabled: !Services.busy && root.selectedIndex >= 0
                             && !!root.det && String(root.det.name || "").length > 0
                             && String(root.det.load || "") !== "masked"
                             && (root.det.canStart === true || root.det.canStop === true)
                    onClicked: root.askOrRun(root.selectedIndex, "restart")
                }
            }
        }
    }

    Toast {
        id: toast
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 16
        anchors.horizontalCenter: parent.horizontalCenter
    }

    FormDialog {
        id: confirmDialog
        parent: root
        destructive: true
        iconSource: "dialog-warning"
        titleText: root.confirmTitle()
        bodyText: root.confirmBody()
        confirmLabel: qsTr("Yes, continue")
        cancelLabel: qsTr("Cancel")
        onConfirm: {
            root.runAction(root.pendingIndex, root.pendingAction)
            root.pendingIndex = -1
            root.pendingAction = ""
            confirmDialog.close()
        }
    }

    Component.onCompleted: {
        Services.autoRefreshMs = root.pollingWanted ? root.wantedRefreshMs : 0
        Services.refresh()
        Journal.reload()
    }
    Component.onDestruction: {
        Services.autoRefreshMs = 0
        Journal.follow = false
    }
}

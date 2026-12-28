import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Navigation rail per design 2.0: brand header, grouped scrollable sections,
// pinned live footer. Group layout follows docs/EXPANSION_PLAN.md §1.1.
//
// The model is ONE flat row list (group header / page / separator) rebuilt
// whenever a group is opened or the rail collapsed. Every delegate therefore
// has a fixed height and the ListView can always scroll the whole rail - the
// rail cannot overflow. Previously the group height was hand-computed from the
// child count inside a nested Repeater, and group children were hidden while
// the rail was collapsed, which made CPU/RAM/SWAP/GPU/VRAM/Disks/Ethernet/
// Wi-Fi/Temperatures unreachable at 72 px.
QQC.Pane {
    id: root
    property int currentIndex: 0
    property bool expanded: !Settings.sidebarCollapsed
    // GamingPage section alias (12a/12b/12c) — Main.qml reads this before navigating.
    property string pendingSection: "gaming"
    // Mirrors window.gamingSection so the delegate can highlight the right alias.
    property string activeSection: "gaming"
    signal selected(int index)

    implicitWidth: expanded ? 240 : 72
    width: implicitWidth
    height: parent ? parent.height : 0
    padding: 0
    Behavior on implicitWidth { NumberAnimation { duration: 200; easing.type: Easing.OutCubic } }

    background: Rectangle {
        color: Theme.panel
        Rectangle { anchors.fill: parent; color: Theme.cardTranslucent; visible: Theme.dark }
        Rectangle { width: 1; height: parent.height; anchors.right: parent.right; color: Theme.outline }
    }

    // ---- grouped navigation model ----------------------------------------
    // idx = page index in window.pageNames (src/qml/Main.qml:20). When a page is
    // added there, append it to the group here; nothing else has to change.
    readonly property var groups: [
        { gid: "overview", title: qsTr("Overview"), items: [
              { idx: 0, title: qsTr("Dashboard"), icon: "view-grid-symbolic" },
              { idx: 1, title: qsTr("Processes"), icon: "system-run" }
          ] },
        { gid: "performance", title: qsTr("Performance"), items: [
              { idx: 2, title: qsTr("Monitoring"), icon: "office-chart-line" },
              { idx: 3, title: "CPU", icon: "cpu" },
              { idx: 4, title: qsTr("Memory"), icon: "memory" },
              { idx: 5, title: "SWAP", icon: "document-swap" },
              { idx: 6, title: "GPU", icon: "video-x-generic" },
              { idx: 7, title: "VRAM", icon: "drive-harddisk" },
              { idx: 8, title: qsTr("Disks"), icon: "drive-multidisk" },
              { idx: 9, title: "Ethernet", icon: "network-wired" },
              { idx: 10, title: "Wi-Fi", icon: "network-wireless" }
          ] },
        { gid: "hardware", title: qsTr("Hardware"), items: [
              { idx: 11, title: qsTr("Temperatures"), icon: "speedometer" },
              { idx: 18, title: qsTr("Power"), icon: "battery" }
          ] },
        { gid: "gaming", title: qsTr("Gaming & media"), items: [
              { idx: 12, title: qsTr("Gaming"), icon: "input-gaming", section: "gaming" },
              { idx: 12, title: qsTr("MangoHud"), icon: "speedometer", section: "overlay" },
              { idx: 12, title: qsTr("OBS"), icon: "camera-video", section: "obs" },
              { idx: 12, title: qsTr("Optimization"), icon: "cpu", section: "optimize" }
          ] },
        { gid: "system", title: qsTr("System"), items: [
              { idx: 16, title: qsTr("Users"), icon: "system-users" },
              { idx: 14, title: qsTr("Services"), icon: "preferences-desktop-effects" },
              { idx: 13, title: qsTr("Autostart"), icon: "kt-start" },
              { idx: 15, title: qsTr("Event Log"), icon: "text-x-generic" },
              { idx: 19, title: qsTr("Security"), icon: "security-database" },
              { idx: 20, title: qsTr("Apps"), icon: "package-x-generic" }
          ] },
        { gid: "preferences", title: qsTr("Preferences"), items: [
              { idx: 17, title: qsTr("Settings"), icon: "configure" }
          ] }
    ]

    // Open/closed state per group. Reassigned, never mutated in place, so the
    // rows binding (and the ListView) actually re-evaluates.
    property var openGroups: ({ overview: true, performance: true, hardware: true,
                                gaming: true, system: true, preferences: true })

    function toggleGroup(gid) {
        const next = Object.assign({}, openGroups)
        next[gid] = !(openGroups[gid] !== false)
        openGroups = next
    }

    function groupOf(i) {
        for (const g of groups)
            for (const it of g.items)
                if (it.idx === i) return g.gid
        return ""
    }

    function groupHasActive(gid) { return gid !== "" && groupOf(currentIndex) === gid }

    readonly property var rows: {
        const out = []
        const wide = expanded
        for (const g of groups) {
            const isOpen = openGroups[g.gid] !== false
            if (wide) {
                out.push({ t: "h", gid: g.gid, title: g.title, open: isOpen })
            } else if (out.length) {
                out.push({ t: "sep" })
            }
            for (const it of g.items) {
                if (wide && !isOpen) continue
                out.push({ t: "i", idx: it.idx, title: it.title, icon: it.icon,
                           section: it.section ?? "" })
            }
        }
        return out
    }

    function rowHeight(r) {
        if (r.t === "sep") return 13
        if (r.t === "h") return 26
        return expanded ? 42 : 40
    }

    function rowIndexOfPage(i) {
        for (let r = 0; r < rows.length; ++r)
            if (rows[r].idx === i) return r
        return -1
    }

    // Keep the selected page on screen: open its group, then scroll to it.
    // The offset is computed by hand because positionViewAtIndex() called during
    // a layout pass (while the ListView still has its pre-layout content height)
    // can scroll a row that is already visible up past the top edge and hide the
    // first group header. A zero-height view cannot be scrolled at all, so the
    // request is retried once the view has a real height.
    property bool revealPending: false

    function revealCurrent() {
        const gid = groupOf(currentIndex)
        if (gid && openGroups[gid] === false) toggleGroup(gid)
        if (nav.height <= 0) { revealPending = true; return }
        const r = rowIndexOfPage(currentIndex)
        if (r < 0) return
        let y = 0
        for (let i = 0; i < r; ++i) y += rowHeight(rows[i]) + nav.spacing
        const h = rowHeight(rows[r])
        if (y < nav.contentY)
            nav.contentY = y
        else if (y + h > nav.contentY + nav.height)
            nav.contentY = y + h - nav.height
    }

    // single source of truth so the Settings page and the rail stay in sync
    function setExpanded(v) { Settings.sidebarCollapsed = !v }

    onCurrentIndexChanged: Qt.callLater(revealCurrent)
    onRowsChanged: Qt.callLater(revealCurrent)
    Component.onCompleted: Qt.callLater(revealCurrent)

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // ---- brand header --------------------------------------------------
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 78
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 8
                spacing: 10
                Kirigami.Icon {
                    Layout.preferredWidth: 38
                    Layout.preferredHeight: 38
                    source: "qrc:/qt/qml/org/mrbrodacz/taskmanager/resources/icons/app.svg"
                    fallback: "utilities-system-monitor"
                }
                ColumnLayout {
                    visible: root.expanded
                    spacing: 0
                    Layout.fillWidth: true
                    Text { text: "MrBrodacz"; font.pixelSize: 16; font.bold: true; color: Theme.text; elide: Text.ElideRight }
                    Text { text: qsTr("Task Manager"); font.pixelSize: 11; color: Theme.subtext }
                }
                Item { Layout.fillWidth: true; visible: root.expanded }
                QQC.ToolButton {
                    icon.name: root.expanded ? "arrow-left" : "arrow-right"
                    flat: true
                    onClicked: root.setExpanded(!root.expanded)
                    QQC.ToolTip.text: root.expanded ? qsTr("Collapse") : qsTr("Expand")
                    QQC.ToolTip.visible: hovered
                }
            }
        }

        // ---- navigation list -----------------------------------------------
        ListView {
            id: nav
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0 // the list is what gives way, never the rail
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            model: root.rows
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            spacing: 2

            // first real height: finish the reveal that was requested too early
            onHeightChanged: if (height > 0 && root.revealPending) {
                root.revealPending = false
                Qt.callLater(root.revealCurrent)
            }

            delegate: Item {
                id: row
                required property var modelData
                width: nav.width
                height: root.rowHeight(modelData)
                QQC.ToolTip.text: row.modelData.title || ""
                QQC.ToolTip.visible: !root.expanded && rowMouse.containsMouse
                QQC.ToolTip.delay: 400

                // separator between groups while the rail is collapsed
                Rectangle {
                    visible: row.modelData.t === "sep"
                    anchors { left: parent.left; right: parent.right }
                    y: 6
                    height: 1
                    color: Theme.outline
                }

                // group header: uppercase label + chevron, toggles the group
                Item {
                    id: header
                    visible: row.modelData.t === "h"
                    anchors.fill: parent
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 4
                        anchors.rightMargin: 2
                        spacing: 6
                        Rectangle { // accent tick marks the group holding the current page
                            Layout.preferredWidth: 3
                            Layout.preferredHeight: 12
                            radius: 2
                            color: root.groupHasActive(row.modelData.gid) ? Theme.accent : "transparent"
                        }
                        Text {
                            Layout.fillWidth: true
                            text: row.modelData.title
                            font.pixelSize: 10
                            font.bold: true
                            font.capitalization: Font.AllUppercase
                            color: root.groupHasActive(row.modelData.gid) ? Theme.accent : Theme.subtext
                            elide: Text.ElideRight
                        }
                        Kirigami.Icon {
                            Layout.preferredWidth: 14
                            Layout.preferredHeight: 14
                            source: row.modelData.open ? "arrow-down" : "arrow-up"
                            isMask: true
                            color: Theme.subtext
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.toggleGroup(row.modelData.gid)
                    }
                }

                // page row
                Item {
                    visible: row.modelData.t === "i"
                    anchors.fill: parent
                    NavPill {
                        anchors.fill: parent
                        active: row.modelData.idx === root.currentIndex
                            && (String(row.modelData.section ?? "") === ""
                                || String(row.modelData.section ?? "") === root.activeSection)
                        hovered: rowMouse.containsMouse
                        expanded: root.expanded
                        text: row.modelData.title || ""
                        icon: row.modelData.icon || ""
                    }
                }
                MouseArea {
                    id: rowMouse
                    anchors.fill: parent
                    enabled: row.modelData.t === "i"
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton
                    cursorShape: row.modelData.t === "i" ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: {
                        // Set section before navigating so GamingPage reads it on load.
                        root.pendingSection = String(row.modelData.section ?? "") || "gaming"
                        root.selected(row.modelData.idx)
                    }
                }
            }

            // ---- live footer, INSIDE the scrolling list ----------------------
            // §5.9: with 7 groups / ~30 entries a pinned footer could clip or eat
            // the viewport. As ListView.footer it scrolls with the rows, so the
            // whole rail always reaches its last entry plus the live meters.
            footer: Item {
                width: nav.width
                visible: root.expanded
                height: foot.visible ? foot.implicitHeight + 22 : 0
                ColumnLayout {
                    id: foot
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    anchors.margins: 14
                    anchors.topMargin: 8
                    spacing: 7
                    visible: root.expanded

                    Rectangle { Layout.preferredHeight: 1; Layout.fillWidth: true; color: Theme.outline }

                    RowLayout {
                        spacing: 8
                        Layout.fillWidth: true
                        Rectangle { Layout.preferredWidth: 3; Layout.preferredHeight: 15; radius: 2; color: Theme.accent }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Live · %1 s").arg(Settings.refreshMs < 1000 ? "0,5" : String(Math.round(Settings.refreshMs / 1000)))
                            font.pixelSize: 12
                            font.bold: true
                            color: Theme.text
                        }
                    }

                    Repeater {
                        model: [
                            { icon: "cpu", label: "CPU", value: Monitor.cpu.usage < 0 ? "—" : Math.round(Monitor.cpu.usage) + " %" },
                            { icon: "memory", label: qsTr("RAM"), value: Math.round(Monitor.mem.usagePercent) + " %" },
                            { icon: "video-x-generic", label: "GPU", value: Monitor.gpu.utilization < 0 ? "—" : Math.round(Monitor.gpu.utilization) + " %" }
                        ]
                        delegate: RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            spacing: 8
                            Kirigami.Icon { Layout.preferredWidth: 16; Layout.preferredHeight: 16; source: modelData.icon; isMask: true; color: Theme.subtext }
                            Text { text: modelData.label; font.pixelSize: 11; color: Theme.subtext }
                            Item { Layout.fillWidth: true }
                            Text { text: modelData.value; font.pixelSize: 11; color: Theme.text; horizontalAlignment: Text.AlignRight }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Kirigami.Icon { Layout.preferredWidth: 16; Layout.preferredHeight: 16; source: "network-workgroup"; isMask: true; color: Theme.subtext }
                        Text {
                            Layout.fillWidth: true
                            text: "↓ %1  ↑ %2".arg(App.fmtRate(Monitor.net.rxRate)).arg(App.fmtRate(Monitor.net.txRate))
                            font.pixelSize: 11
                            color: Theme.text
                            elide: Text.ElideRight
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Kirigami.Icon { Layout.preferredWidth: 16; Layout.preferredHeight: 16; source: "network-wireless"; isMask: true; color: Monitor.net.hasWifi ? Theme.wifiColor : Theme.subtext }
                        Text {
                            Layout.fillWidth: true
                            text: qsTr("Wi-Fi")
                            font.pixelSize: 11
                            color: Theme.subtext
                        }
                        Text {
                            text: {
                                if (!Monitor.net.hasWifi) return qsTr("none")
                                const w = Monitor.net.interfaces.filter(i => i.wifi)
                                return w.some(i => i.up && (i.ssid || "")) ? qsTr("Connected") : qsTr("Disconnected")
                            }
                            font.pixelSize: 11
                            color: Theme.text
                        }
                    }
                }
            }
        }
    }
}

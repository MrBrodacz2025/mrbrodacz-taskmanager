import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// Process explorer: search, filter, sort, group, kill, renice, affinity, details.
Item {
    id: root

    // Sorting/filtering lives in the C++ model (ProcessModel): the Qt 6.10+
    // QML SortFilterProxyModel cannot express this multi-role text search.
    property string sortRole: "cpu"
    property bool sortDescending: true
    property bool grouped: false
    property string searchText: ""
    property string userFilter: ""
    Kirigami.Theme.colorSet: Kirigami.Theme.View
    Kirigami.Theme.backgroundColor: Theme.card
    Kirigami.Theme.textColor: Theme.text
    Kirigami.Theme.highlightColor: Theme.accent
    Kirigami.Theme.highlightedTextColor: Theme.text
    property string kindFilter: ""
    property var selectedProc: null          // {pid,name} for the drawer
    property var procDetails: ({})

    Binding { target: Monitor.processes; property: "sortRole"; value: root.sortRole }
    Binding { target: Monitor.processes; property: "sortDescending"; value: root.sortDescending }
    Binding { target: Monitor.processes; property: "filterText"; value: root.searchText }
    Binding { target: Monitor.processes; property: "userFilter"; value: root.userFilter }
    Binding { target: Monitor.processes; property: "kindFilter"; value: root.kindFilter }

    ListModel { id: groupsModel }

    function refreshGroups() {
        groupsModel.clear()
        const g = Monitor.processes.groupedSummary()
        for (const item of g) groupsModel.append(item)
    }

    function notifyError(msg) {
        if (!msg || msg.length === 0) return
        toast.text = msg
        toast.opacity = 1
        toastTimer.restart()
    }

    Connections {
        target: Monitor
        function onTicked() { if (root.grouped) root.refreshGroups() }
    }

    Timer { id: toastTimer; interval: 4000; onTriggered: toast.opacity = 0 }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.pageMargin
        anchors.rightMargin: Theme.pageMargin
        anchors.topMargin: Theme.pageMargin
        anchors.bottomMargin: 12
        spacing: 12

        PageHeader {
            title: qsTr("Processes")
            subtitle: qsTr("%1 running · %2 hidden").arg(Monitor.processes.total)
                .arg(Monitor.processes.total - Monitor.processes.count)
        }

        // ---- summary cards (design 2.0) ----------------------------------------
        GridLayout {
            Layout.fillWidth: true
            visible: !root.grouped
            columns: root.width > 1100 ? 4 : root.width > 620 ? 2 : 1
            rowSpacing: Theme.gridSpacing
            columnSpacing: Theme.gridSpacing

            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 112
                title: "CPU"
                iconSource: "cpu"
                tint: Theme.cpuColor
                valueText: Monitor.cpu.usage < 0 ? "—" : App.fmtNum(Monitor.cpu.usage, 0) + " %"
                subText: App.fmtNum(Monitor.cpu.freqMhz / 1000, 2) + " GHz"
                series: Monitor.cpu.usageHistory
                chartMax: 100
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 112
                title: qsTr("Memory")
                iconSource: "memory"
                tint: Theme.memColor
                valueText: App.fmtNum(Monitor.mem.usagePercent, 0) + " %"
                subText: "%1 / %2".arg(App.fmtBytes(Monitor.mem.used)).arg(App.fmtBytes(Monitor.mem.total))
                series: Monitor.mem.usageHistory
                chartMax: 100
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 112
                title: "GPU"
                iconSource: "video-x-generic"
                tint: Theme.gpuColor
                valueText: Monitor.gpu.utilization < 0 ? "—" : App.fmtNum(Monitor.gpu.utilization, 0) + " %"
                subText: Monitor.gpu.vramTotal > 0
                    ? "VRAM %1 / %2".arg(App.fmtBytes(Monitor.gpu.vramUsed)).arg(App.fmtBytes(Monitor.gpu.vramTotal))
                    : qsTr("no data")
                series: Monitor.gpu.utilHistory
                chartMax: 100
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 112
                title: qsTr("Processes")
                iconSource: "system-run"
                tint: Theme.text
                valueText: String(Monitor.processes.total)
                subText: qsTr("%1 visible after filters").arg(Monitor.processes.count)
            }
        }

        // ---- toolbar -------------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            QQC.TextField {
                id: searchField
                Layout.preferredWidth: 260
                placeholderText: qsTr("Search process…")
                leftPadding: 30
                rightPadding: 30
                onTextChanged: root.searchText = text
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: Theme.card
                    border.width: searchField.activeFocus ? 1 : 0
                    border.color: Theme.accent
                }
                Kirigami.Icon {
                    anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
                    width: 14; height: 14
                    source: "system-search"
                    isMask: true
                    color: Theme.subtext
                }
                QQC.ToolButton {
                    anchors { right: parent.right; rightMargin: 2; verticalCenter: parent.verticalCenter }
                    visible: searchField.text.length > 0
                    icon.name: "edit-clear-symbolic"
                    flat: true
                    onClicked: searchField.text = ""
                }
            }

            DarkComboBox {
                id: kindCombo
                Layout.preferredWidth: 170
                model: ["", "apps", "kernel"]
                displayText: currentIndex === 1 ? qsTr("Applications only")
                    : currentIndex === 2 ? qsTr("Kernel threads") : qsTr("All processes")
                onActivated: root.kindFilter = modelText
            }

            DarkComboBox {
                id: userCombo
                Layout.preferredWidth: 170
                model: ["", ...new Set(Monitor.processes.groupedSummary()
                        .map(g => g.user))].sort((a, b) => (a === "" ? -1 : b === "" ? 1 : a.localeCompare(b)))
                displayText: currentIndex === 0 ? qsTr("All users") : model[currentIndex]
                onActivated: root.userFilter = currentIndex === 0 ? "" : modelText
            }

            QQC.Button {
                id: groupBtn
                checkable: true
                text: qsTr("Group by app")
                checked: root.grouped
                font.pixelSize: 12
                palette.buttonText: groupBtn.checked ? Theme.text : Theme.subtext
                onToggled: { root.grouped = checked; if (checked) refreshGroups() }
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: groupBtn.checked ? Qt.alpha(Theme.accent, 0.16)
                           : groupBtn.hovered ? Theme.cardHover : "transparent"
                    border.width: 1
                    border.color: groupBtn.checked ? Qt.alpha(Theme.accent, 0.45) : Theme.outline
                    Behavior on color { ColorAnimation { duration: Theme.animMs } }
                }
            }

            Item { Layout.fillWidth: true }

            // accent-outline action button per mockup
            QQC.Button {
                id: killBtn
                text: qsTr("End process")
                icon.name: "process-stop"
                enabled: root.selectedProc !== null
                onClicked: { killPid = root.selectedProc.pid; killForce = false; killDialog.open() }
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: killBtn.hovered && killBtn.enabled ? Qt.alpha(Theme.danger, 0.12) : "transparent"
                    border.width: 1
                    border.color: killBtn.enabled ? Theme.danger : Theme.outline
                    Behavior on color { ColorAnimation { duration: Theme.animMs } }
                }
                palette.buttonText: killBtn.enabled ? Theme.danger : Theme.subtext
            }

            QQC.Button {
                id: refreshBtn
                text: qsTr("Refresh now")
                flat: true
                font.pixelSize: 12
                icon.name: "view-refresh"
                palette.buttonText: refreshBtn.hovered ? Theme.text : Theme.subtext
                onClicked: Monitor.processes.refresh()
            }
        }

        // ---- column header --------------------------------------------------
        RowLayout {
            visible: !root.grouped
            Layout.fillWidth: true
            Layout.leftMargin: 8
            spacing: 0
            Repeater {
                model: [
                    { label: qsTr("Application"), role: "name", w: 3, align: Text.AlignLeft },
                    { label: "PID", role: "pid", w: 0.7, align: Text.AlignRight },
                    { label: qsTr("CPU"), role: "cpu", w: 0.8, align: Text.AlignRight },
                    { label: qsTr("Memory"), role: "rss", w: 1, align: Text.AlignRight },
                    { label: qsTr("GPU"), role: "gpuMemMb", w: 0.8, align: Text.AlignRight },
                    { label: qsTr("Disk ↓/↑"), role: "ioRead", w: 1.4, align: Text.AlignRight },
                    { label: qsTr("User"), role: "user", w: 1, align: Text.AlignLeft }
                ]
                delegate: RowLayout {
                    required property var modelData
                    Layout.preferredWidth: (listView.width - 20) * modelData.w / 8.7
                    Layout.maximumWidth: Layout.preferredWidth
                    spacing: 2
                    QQC.ItemDelegate {
                        Layout.fillWidth: true
                        height: 30
                        padding: 2
                        background: null
                        contentItem: Text {
                            text: modelData.label
                            font.pixelSize: 12
                            font.bold: true
                            color: root.sortRole === modelData.role ? Theme.accent : Theme.subtext
                            horizontalAlignment: modelData.align
                        }
                        onClicked: {
                            if (root.sortRole === modelData.role) root.sortDescending = !root.sortDescending
                            else { root.sortRole = modelData.role; root.sortDescending = modelData.role !== "name" && modelData.role !== "user" && modelData.role !== "pid" }
                        }
                        QQC.ToolTip.visible: hovered
                        QQC.ToolTip.text: qsTr("Sort by %1").arg(modelData.label)
                    }
                    Text {
                        visible: root.sortRole === modelData.role
                        text: root.sortDescending ? "▼" : "▲"
                        font.pixelSize: 9
                        color: Theme.accent
                        Layout.rightMargin: 4
                    }
                }
            }
        }

        // ---- rows -------------------------------------------------------------
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radius
            color: "transparent"

            // grouped view
            ListView {
                id: groupedView
                anchors.fill: parent
                visible: root.grouped
                model: groupsModel
                clip: true
                spacing: 4
                QQC.ScrollBar.vertical: QQC.ScrollBar {}

                delegate: Rectangle {
                    id: groupRow
                    required property string group
                    required property string user
                    required property int count
                    required property double cpu
                    // bytes: "real" because a process over 2 GiB does not fit an int,
                    // and the truncated value reaches the byte formatter as -1
                    required property real rss
                    width: groupedView.width - 8
                    height: 48
                    radius: Theme.radiusSmall
                    color: gHover.hovered ? Theme.cardHover : Theme.card
                    border.width: 1
                    border.color: Theme.outline
                    MouseArea {
                        id: gHover
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: { groupDrawer.groupName = groupRow.group; groupDrawer.open() }
                    }
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 10
                        Kirigami.Icon {
                            Layout.preferredWidth: 20; Layout.preferredHeight: 20
                            source: groupRow.group
                            fallback: "application-x-executable"
                        }
                        Text {
                            text: groupRow.group
                            font.bold: true
                            color: Theme.text
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Text {
                            text: groupRow.user
                            font.pixelSize: 11
                            color: Theme.subtext
                        }
                        Text {
                            text: groupRow.count > 1 ? "×" + groupRow.count : ""
                            font.pixelSize: 11
                            color: Theme.subtext
                            Layout.preferredWidth: 34
                        }
                        Text {
                            text: App.fmtNum(groupRow.cpu, 1) + " %"
                            font: Theme.mono
                            color: Theme.usageColor(groupRow.cpu)
                            Layout.preferredWidth: 60
                            horizontalAlignment: Text.AlignRight
                        }
                        Text {
                            text: App.fmtBytes(groupRow.rss)
                            font: Theme.mono
                            color: Theme.text
                            Layout.preferredWidth: 80
                            horizontalAlignment: Text.AlignRight
                        }
                    }
                }
                Text {
                    anchors.centerIn: parent
                    visible: groupedView.count === 0
                    text: qsTr("No data yet")
                    color: Theme.subtext
                }
            }

            // flat process view
            ListView {
                id: listView
                anchors.fill: parent
                visible: !root.grouped
                model: Monitor.processes
                clip: true
                reuseItems: true
                boundsBehavior: Flickable.StopAtBounds
                QQC.ScrollBar.vertical: QQC.ScrollBar { id: vbar }

                delegate: Rectangle {
                    id: procRow
                    required property int pid
                    required property string name
                    required property string user
                    required property double cpu
                    required property double memPercent
                    required property real rss
                    required property double gpuMemMb
                    required property double ioRead
                    required property double ioWrite
                    required property bool ioAvailable
                    required property int nice
                    required property int threads
                    property bool kernel: procRow.name === "" || exe.startsWith("[kernel]")
                    required property string exe

                    width: listView.width - 12
                    height: 34
                    radius: 8
                    color: rowMouse.containsMouse ? Theme.cardHover
                         : (selectedProc && selectedProc.pid === procRow.pid) ? Qt.alpha(Theme.accent, 0.12) : "transparent"
                    Behavior on color { ColorAnimation { duration: 120 } }

                    MouseArea {
                        id: rowMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton | Qt.RightButton
                        onClicked: (mouse) => {
                            if (mouse.button === Qt.RightButton)
                                ctxRow = procRow, ctxMenu.popup(procRow, mouse.x, mouse.y)
                            else {
                                root.selectedProc = { pid: procRow.pid, name: procRow.name }
                                root.procDetails = Monitor.processes.details(procRow.pid)
                                detailsDrawer.open()
                            }
                        }
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        spacing: 0
                        Item {
                            Layout.preferredWidth: (listView.width - 20) * 3 / 8.7
                            Layout.fillWidth: false
                            Layout.fillHeight: true
                            RowLayout {
                                anchors.fill: parent
                                spacing: 8
                                Kirigami.Icon {
                                    visible: !procRow.kernel
                                    Layout.preferredWidth: 16; Layout.preferredHeight: 16
                                    source: procRow.name
                                    fallback: procRow.kernel ? "gear" : "application-x-executable"
                                }
                                Text {
                                    text: procRow.name + (procRow.nice !== 0
                                        ? "  (" + qsTr("nice %1").arg(procRow.nice) + ")" : "")
                                    font.pixelSize: 13
                                    color: procRow.kernel ? Theme.subtext : Theme.text
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }
                        }
                        Text {
                            Layout.preferredWidth: (listView.width - 20) * 0.7 / 8.7
                            text: procRow.pid
                            font.family: "monospace"
                            font.pixelSize: 12
                            color: Theme.subtext
                            horizontalAlignment: Text.AlignRight
                        }
                        Text {
                            Layout.preferredWidth: (listView.width - 20) * 0.8 / 8.7
                            text: App.fmtNum(procRow.cpu, 1) + "%"
                            font.family: "monospace"
                            font.pixelSize: 12
                            color: Theme.usageColor(procRow.cpu)
                            horizontalAlignment: Text.AlignRight
                        }
                        Text {
                            Layout.preferredWidth: (listView.width - 20) * 1 / 8.7
                            text: App.fmtBytes(procRow.rss)
                            font.family: "monospace"
                            font.pixelSize: 12
                            color: Theme.usageColor(procRow.memPercent)
                            horizontalAlignment: Text.AlignRight
                        }
                        Text {
                            Layout.preferredWidth: (listView.width - 20) * 0.8 / 8.7
                            text: Number.isNaN(procRow.gpuMemMb) ? "—" : App.fmtBytes(procRow.gpuMemMb * 1024 * 1024)
                            font.family: "monospace"
                            font.pixelSize: 12
                            color: Theme.subtext
                            horizontalAlignment: Text.AlignRight
                        }
                        Text {
                            Layout.preferredWidth: (listView.width - 20) * 1.4 / 8.7
                            text: procRow.ioAvailable
                                ? App.fmtRate(procRow.ioRead) + " / " + App.fmtRate(procRow.ioWrite) : "—"
                            font.family: "monospace"
                            font.pixelSize: 12
                            color: Theme.subtext
                            horizontalAlignment: Text.AlignRight
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            text: procRow.user
                            font.pixelSize: 12
                            color: Theme.subtext
                            elide: Text.ElideRight
                        }
                    }
                }

                Text {
                    anchors.centerIn: parent
                    visible: listView.count === 0
                    text: qsTr("No matching processes")
                    color: Theme.subtext
                }
            }
        }

        // ---- status line -----------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            Text {
                text: qsTr("Items: %1").arg(root.grouped ? groupsModel.count : Monitor.processes.count)
                font.pixelSize: 11
                color: Theme.subtext
            }
            Item { Layout.fillWidth: true }
            Text {
                id: toast
                opacity: 0
                font.pixelSize: 12
                font.bold: true
                color: Theme.danger
                Behavior on opacity { NumberAnimation { duration: 400 } }
            }
        }
    }

    // ---- context menu ---------------------------------------------------------
    property var ctxRow: null
    QQC.Menu {
        id: ctxMenu
        title: qsTr("Process actions")
        QQC.MenuItem {
            text: qsTr("Show details")
            icon.name: "dialog-information"
            onTriggered: {
                root.selectedProc = { pid: ctxRow.pid, name: ctxRow.name }
                root.procDetails = Monitor.processes.details(ctxRow.pid)
                detailsDrawer.open()
            }
        }
        QQC.MenuItem {
            text: qsTr("Change priority…")
            icon.name: "view-sort"
            onTriggered: { niceDialog.niceValue = ctxRow.nice; nicePid = ctxRow.pid; niceDialog.open() }
        }
        QQC.MenuItem {
            text: qsTr("Set CPU affinity…")
            icon.name: "cpu"
            onTriggered: {
                affPid = ctxRow.pid
                affText.text = Monitor.processes.details(ctxRow.pid).affinity ?? "0"
                affDialog.open()
            }
        }
        QQC.MenuSeparator {}
        QQC.MenuItem {
            text: qsTr("End process")
            icon.name: "process-stop"
            onTriggered: { killPid = ctxRow.pid; killForce = false; killDialog.open() }
        }
        QQC.MenuItem {
            text: qsTr("Force end")
            icon.name: "dialog-error"
            onTriggered: { killPid = ctxRow.pid; killForce = true; killDialog.open() }
        }
    }

    // ---- dialogs ---------------------------------------------------------------
    property int killPid: 0
    property bool killForce: false
    QQC.Dialog {
        id: killDialog
        title: killForce ? qsTr("Force end process?") : qsTr("End process?")
        modal: true
        standardButtons: QQC.Dialog.Ok | QQC.Dialog.Cancel
        x: (root.width - width) / 2
        y: (root.height - height) / 2.5

        ColumnLayout {
            spacing: 8
            Text {
                text: qsTr("PID %1 will receive %2.").arg(root.killPid)
                    .arg(root.killForce ? "SIGKILL" : "SIGTERM")
                color: Theme.text
                font.pixelSize: 13
            }
            Text {
                text: root.killForce ? qsTr("Unsaved data in the app may be lost.")
                                     : qsTr("The application may ask you to save your work.")
                color: Theme.warning
                font.pixelSize: 12
                visible: root.killForce
            }
        }
        onAccepted: {
            const err = Monitor.processes.terminate(root.killPid, root.killForce)
            root.notifyError(err)
            close()
        }
    }

    property int nicePid: 0
    QQC.Dialog {
        id: niceDialog
        title: qsTr("Scheduling priority")
        modal: true
        standardButtons: QQC.Dialog.Ok | QQC.Dialog.Cancel
        x: (root.width - width) / 2
        y: (root.height - height) / 2.5
        property int niceValue: 0

        ColumnLayout {
            spacing: 10
            width: 320
            RowLayout {
                Layout.fillWidth: true
                Text { text: "-20"; color: Theme.subtext; font: Theme.mono }
                QQC.Slider {
                    id: niceSlider
                    Layout.fillWidth: true
                    from: -20; to: 19; stepSize: 1
                    value: niceDialog.niceValue
                    onMoved: niceDialog.niceValue = value
                }
                Text { text: "19"; color: Theme.subtext; font: Theme.mono }
            }
            Text {
                text: qsTr("nice = %1  (%2)").arg(niceDialog.niceValue)
                    .arg(niceDialog.niceValue <= -10 ? qsTr("highest priority")
                         : niceDialog.niceValue >= 10 ? qsTr("lowest priority") : qsTr("normal"))
                color: Theme.text
                font.pixelSize: 12
            }
        }
        onAccepted: {
            const err = Monitor.processes.setPriority(root.nicePid, niceDialog.niceValue)
            root.notifyError(err)
            close()
        }
    }

    property int affPid: 0
    QQC.Dialog {
        id: affDialog
        title: qsTr("CPU affinity")
        modal: true
        standardButtons: QQC.Dialog.Ok | QQC.Dialog.Cancel
        x: (root.width - width) / 2
        y: (root.height - height) / 2.5
        property int cpuCount: Monitor.cpu.cores

        ColumnLayout {
            spacing: 8
            width: 340
            Text {
                text: qsTr("Allowed CPUs (0–%1). Examples: “0-7”, “0,2,4”").arg(affDialog.cpuCount - 1)
                color: Theme.subtext
                font.pixelSize: 12
                wrapMode: Text.WordWrap
            }
            QQC.TextField {
                id: affText
                Layout.fillWidth: true
                placeholderText: "0-7"
            }
        }
        onAccepted: {
            const err = Monitor.processes.setAffinity(root.affPid, affText.text)
            root.notifyError(err)
            close()
        }
    }

    // ---- details drawer ---------------------------------------------------------
    QQC.Drawer {
        id: detailsDrawer
        edge: Qt.RightEdge
        width: Math.min(460, root.width * 0.8)
        height: parent.height
        modal: false
        background: Rectangle { color: Theme.panel }

        

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                Text {
                    id: gdTitle
                    text: ""
                    font: Theme.h2
                    color: Theme.text
                }
                Item { Layout.fillWidth: true }
                QQC.ToolButton {
                    icon.name: "dialog-close"
                    onClicked: detailsDrawer.close()
                }
            }

            Text {
                text: root.selectedProc ? "PID " + root.selectedProc.pid : ""
                color: Theme.subtext
                font: Theme.mono
            }

            QQC.ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                ColumnLayout {
                    width: parent.width
                    spacing: 4
                    Repeater {
                        model: Object.keys(root.procDetails).filter(k =>
                            !["status", "environ", "cmdline"].includes(k))
                        delegate: RowLayout {
                            required property string modelData
                            Layout.fillWidth: true
                            spacing: 8
                            property var v: root.procDetails[modelData]
                            Text {
                                text: modelData
                                Layout.preferredWidth: 110
                                color: Theme.subtext
                                font.pixelSize: 12
                            }
                            Text {
                                text: {
                                    const val = parent.v
                                    if (typeof val === "number" && val > 1024 * 1024) return App.fmtBytes(val)
                                    return String(val)
                                }
                                color: Theme.text
                                font.family: "monospace"
                                font.pixelSize: 12
                                Layout.fillWidth: true
                                elide: Text.ElideMiddle
                            }
                        }
                    }
                    Repeater {
                        model: root.procDetails.environ ? Object.keys(root.procDetails.environ) : []
                        delegate: RowLayout {
                            required property string modelData
                            Layout.fillWidth: true
                            spacing: 8
                            Text {
                                text: "env " + modelData
                                Layout.preferredWidth: 160
                                color: Theme.subtext
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                            Text {
                                text: String(root.procDetails.environ[modelData])
                                color: Theme.accent
                                font.family: "monospace"
                                font.pixelSize: 11
                                Layout.fillWidth: true
                                elide: Text.ElideMiddle
                            }
                        }
                    }
                }
                QQC.ScrollBar.vertical: QQC.ScrollBar {}
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                QQC.Button {
                    text: qsTr("End")
                    icon.name: "process-stop"
                    enabled: root.selectedProc !== null
                    onClicked: { killPid = root.selectedProc.pid; killForce = false; killDialog.open() }
                }
                QQC.Button {
                    text: qsTr("Force end")
                    highlighted: true
                    palette.buttonText: "white"
                    enabled: root.selectedProc !== null
                    onClicked: { killPid = root.selectedProc.pid; killForce = true; killDialog.open() }
                }
            }
        }
    }

    QQC.Dialog {
        id: groupDrawer
        property string groupName: ""
        title: qsTr("Processes of %1").arg(groupName)
        modal: true
        x: (root.width - width) / 2
        y: 80
        width: 520
        standardButtons: QQC.Dialog.Close

        function members() { return Monitor.processes.processesOfGroup(groupName) }
        onOpened: gList.model = members()

        ColumnLayout {
            width: parent.width
            ListView {
                id: gList
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(360, contentHeight)
                model: []
                delegate: Rectangle {
                    required property var modelData
                    width: gList.width - 4
                    height: 30
                    radius: 6
                    color: Theme.card
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        Text { text: modelData.name; color: Theme.text; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
                        Text { text: "pid " + modelData.pid; color: Theme.subtext; font.family: "monospace"; font.pixelSize: 11 }
                        Text { text: App.fmtNum(modelData.cpu, 1) + " %"; color: Theme.usageColor(modelData.cpu); font.family: "monospace"; font.pixelSize: 11 }
                        Text { text: App.fmtBytes(modelData.rss); color: Theme.subtext; font.family: "monospace"; font.pixelSize: 11 }
                    }
                }
            }
        }
    }
}

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// XDG + systemd autostart editor. Everything flows through the Autostart model:
// every mutating call returns "" on success or a translated error string, which
// is routed to the shared Toast. No filesystem work happens here in QML.
Item {
    id: root

    // ---- selection state ----------------------------------------------------
    // The details panel reads a snapshot (root.sel) captured by the delegate,
    // because a QAbstractListModel exposes no per-index getter to QML.
    property var sel: null

    // ---- table columns (shared by the header and the row delegate) ----------
    readonly property var columns: [
        { key: "name",   label: qsTr("Application"), weight: 2.6, minWidth: 200 },
        { key: "source", label: qsTr("Source"),      weight: 1.6, minWidth: 130 },
        { key: "status", label: qsTr("Status"),      weight: 1.1, minWidth: 110 },
        { key: "",       label: qsTr("Autostart"),   weight: 0.9, minWidth: 96, align: "right" }
    ]
    readonly property real totalWeight: {
        let sum = 0
        for (const c of columns) sum += (c.weight || 1)
        return sum > 0 ? sum : 1
    }
    // Identical formula to TableHead so the row cells line up with the header.
    function cellWidth(i, avail) {
        const c = root.columns[i]
        return Math.max(c.minWidth || 60, avail * (c.weight || 1) / root.totalWeight)
    }

    readonly property var sourceOptions: [
        { value: "",        label: qsTr("All sources") },
        { value: "user",    label: qsTr("XDG Autostart") },
        { value: "system",  label: qsTr("System (global)") },
        { value: "systemd", label: qsTr("System (user)") }
    ]

    function sourceLabel(s) {
        if (s === "user")    return qsTr("XDG Autostart")
        if (s === "system")  return qsTr("System (global)")
        if (s === "systemd") return qsTr("System (user)")
        return s
    }

    // ---- helpers ------------------------------------------------------------
    function report(err, okMsg) {
        const e = (err === undefined || err === null) ? "" : String(err)
        if (e.length > 0) { toast.show(e, true, "dialog-error"); return }
        if (okMsg && okMsg.length > 0) toast.show(okMsg, false, "dialog-ok-apply")
    }

    function clearSelection() {
        entryList.currentIndex = -1
        root.sel = null
    }

    function requestSort(key) {
        if (!key || key.length === 0) return
        if (key === Autostart.sortKey) Autostart.sortAscending = !Autostart.sortAscending
        else { Autostart.sortKey = key; Autostart.sortAscending = true }
        clearSelection()
    }

    // The design shows ~/.config/autostart/… rather than the absolute path.
    function shortPath(p) {
        const s = String(p || "")
        const home = App.env("HOME")
        if (home && home.length > 0 && s.startsWith(home)) return "~" + s.substring(home.length)
        return s
    }

    function openAdd() {
        entryDialog.editIndex = -1
        entryDialog.titleText = qsTr("Add autostart entry")
        entryDialog.bodyText = qsTr("Written to ~/.config/autostart as a desktop entry.")
        entryDialog.confirmLabel = qsTr("Add")
        dlgName.text = ""; dlgExec.text = ""; dlgComment.text = ""; dlgIcon.text = ""
        entryDialog.open()
    }

    function openEdit() {
        if (!root.sel) return
        entryDialog.editIndex = entryList.currentIndex
        entryDialog.titleText = qsTr("Edit autostart entry")
        entryDialog.bodyText = qsTr("Changes are saved to your user configuration.")
        entryDialog.confirmLabel = qsTr("Save")
        dlgName.text = root.sel.name
        dlgExec.text = root.sel.exec
        dlgComment.text = root.sel.comment
        dlgIcon.text = root.sel.icon
        entryDialog.open()
    }

    Component.onCompleted: Autostart.reload()

    Connections {
        target: Autostart
        function onOperationFinished(ok, message) { toast.show(message, !ok) }
        function onFiltersChanged() { root.clearSelection() }
        function onSortChanged() { root.clearSelection() }
        function onCountChanged() { if (entryList.currentIndex >= Autostart.count) root.clearSelection() }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.pageMargin
        anchors.rightMargin: Theme.pageMargin
        anchors.topMargin: Theme.pageMargin
        anchors.bottomMargin: 12
        spacing: 12

        // ---- header: title left, search + filter + add on the same row ------
        PageHeader {
            title: qsTr("Autostart")
            subtitle: qsTr("Apps launched at login")
            actionsData: [searchField, sourceSelect, addEntryButton, headerRefresh]
        }

        SearchField {
            id: searchField
            Layout.preferredWidth: 300
            Layout.minimumWidth: 170
            placeholder: qsTr("Search applications…")
            text: Autostart.filterText
            onTextChanged: Autostart.filterText = text
        }
        SelectField {
            id: sourceSelect
            Layout.preferredWidth: 205
            iconSource: "view-filter"
            model: root.sourceOptions
            currentValue: Autostart.sourceFilter
            fallbackLabel: qsTr("All sources")
            onPicked: (value) => { Autostart.sourceFilter = value; root.clearSelection() }
        }
        ToolbarButton {
            id: addEntryButton
            text: qsTr("Add entry")
            iconSource: "list-add"
            primary: true
            onClicked: root.openAdd()
        }
        ToolbarButton {
            id: headerRefresh
            iconSource: "view-refresh"
            enabled: !Autostart.busy
            onClicked: Autostart.reload()
        }

        // ---- summary cards (also act as the status filter) ------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gridSpacing

            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 96
                title: qsTr("All entries")
                iconSource: "view-list-text"
                tint: "#7FB2FF"
                valueText: String(Autostart.count)
                subText: qsTr("%1 enabled · %2 disabled").arg(Autostart.enabledCount).arg(Autostart.disabledCount)
                onClicked: Autostart.statusFilter = ""
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 96
                title: qsTr("Enabled")
                iconSource: "media-playback-start"
                tint: Theme.accent
                valueText: String(Autostart.enabledCount)
                onClicked: Autostart.statusFilter = "enabled"
            }
            SummaryCard {
                Layout.fillWidth: true
                Layout.minimumHeight: 96
                title: qsTr("Disabled")
                iconSource: "dialog-cancel"
                tint: Theme.danger
                valueText: String(Autostart.disabledCount)
                onClicked: Autostart.statusFilter = "disabled"
            }
        }

        // ---- table ----------------------------------------------------------
        Rectangle {
            id: tableBox
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 360
            Layout.minimumHeight: 180

            radius: Theme.radius
            color: Theme.card
            border.width: 1
            border.color: Theme.outline
            clip: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                TableHead {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 42
                    Layout.leftMargin: 12
                    Layout.rightMargin: 12
                    columns: root.columns
                    sortKey: Autostart.sortKey
                    sortAscending: Autostart.sortAscending
                    cellHeight: 40
                    onSortRequested: (key) => root.requestSort(key)
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: Theme.outline
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    QQC.ScrollView {
                        id: tableScroll
                        anchors.fill: parent
                        clip: true
                        padding: 0

                        ListView {
                            id: entryList
                            model: Autostart
                            width: tableScroll.availableWidth
                            spacing: 0
                            clip: true
                            reuseItems: true
                            boundsBehavior: Flickable.StopAtBounds
                            highlight: null
                            activeFocusOnTab: true
                            keyNavigationEnabled: true
                            QQC.ScrollBar.vertical: QQC.ScrollBar {}

                            delegate: Rectangle {
                                id: row
                                required property int index
                                required property string name
                                required property string exec
                                required property string comment
                                required property string icon
                                required property string path
                                required property bool autostartEnabled
                                required property string source
                                required property bool deletable
                                required property bool editable
                                required property string unit
                                required property string kind
                                required property string genericName
                                readonly property bool isSel: ListView.isCurrentItem
                                readonly property string secondary:
                                    comment && comment.length > 0 ? comment : genericName

                                function pick() {
                                    root.sel = {
                                        index: index, name: name, exec: exec, comment: comment,
                                        icon: icon, path: path, source: source,
                                        enabled: autostartEnabled, editable: editable,
                                        deletable: deletable, unit: unit, kind: kind,
                                        generic: genericName
                                    }
                                }
                                Component.onCompleted: if (isSel) pick()
                                onIsSelChanged: if (isSel) pick()
                                // keep the details snapshot in step with live edits
                                onNameChanged: if (isSel) pick()
                                onExecChanged: if (isSel) pick()
                                onPathChanged: if (isSel) pick()
                                onIconChanged: if (isSel) pick()
                                onUnitChanged: if (isSel) pick()
                                onSourceChanged: if (isSel) pick()
                                onAutostartEnabledChanged: if (isSel) pick()

                                width: entryList.width
                                height: 52
                                color: isSel ? Qt.alpha(Theme.accent, 0.12)
                                       : (bgArea.containsMouse ? Theme.cardHover : "transparent")
                                Behavior on color { ColorAnimation { duration: Theme.animMs } }
                                radius: Theme.radiusSmall
                                border.width: isSel ? 1 : 0
                                border.color: Theme.accent

                                // selection / hover layer sits behind the cells so the
                                // switch (in its own cell) keeps clicks to itself.
                                MouseArea {
                                    id: bgArea
                                    z: -1
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: { entryList.currentIndex = index; entryList.forceActiveFocus() }
                                }

                                // 1px separator line
                                Rectangle {
                                    visible: row.index < entryList.count - 1
                                    anchors { bottom: parent.bottom; left: parent.left; right: parent.right }
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    height: 1
                                    color: Theme.outline
                                }

                                RowLayout {
                                    id: cellsRow
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    spacing: 12

                                    // Application
                                    Item {
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        Layout.preferredWidth: root.cellWidth(0, parent.width)
                                        Layout.minimumWidth: root.columns[0].minWidth
                                        RowLayout {
                                            anchors.fill: parent
                                            spacing: 10
                                            IconBadge {
                                                source: row.icon
                                                fallbackIcon: "application-x-executable"
                                                size: 34
                                                Layout.preferredWidth: 34
                                                Layout.preferredHeight: 34
                                            }
                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 1
                                                Text {
                                                    text: row.name
                                                    font.pixelSize: 14
                                                    font.bold: true
                                                    color: Theme.text
                                                    elide: Text.ElideRight
                                                    Layout.fillWidth: true
                                                }
                                                Text {
                                                    visible: row.secondary.length > 0
                                                    text: row.secondary
                                                    font.pixelSize: 11
                                                    color: Theme.subtext
                                                    elide: Text.ElideRight
                                                    Layout.fillWidth: true
                                                }
                                            }
                                        }
                                    }

                                    // Source
                                    Item {
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        Layout.preferredWidth: root.cellWidth(1, parent.width)
                                        Layout.minimumWidth: root.columns[1].minWidth
                                        Text {
                                            anchors.left: parent.left
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: root.sourceLabel(row.source)
                                            font.pixelSize: 13
                                            color: row.source === "systemd" ? Theme.warning : Theme.text
                                            elide: Text.ElideRight
                                        }
                                    }

                                    // Status
                                    Item {
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        Layout.preferredWidth: root.cellWidth(2, parent.width)
                                        Layout.minimumWidth: root.columns[2].minWidth
                                        StatusDot {
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            tint: row.autostartEnabled ? Theme.success : Theme.subtext
                                            text: row.autostartEnabled ? qsTr("Enabled", "entry state") : qsTr("Disabled", "entry state")
                                        }
                                    }

                                    // Autostart switch
                                    Item {
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        Layout.preferredWidth: root.cellWidth(3, parent.width)
                                        Layout.minimumWidth: root.columns[3].minWidth
                                        SwitchPill {
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            checked: row.autostartEnabled
                                            onToggled: (on) => {
                                                const err = Autostart.setEnabled(row.index, on)
                                                root.report(err, on ? qsTr("Autostart enabled") : qsTr("Autostart disabled"))
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // busy overlay
                    RowLayout {
                        visible: Autostart.busy
                        anchors.centerIn: parent
                        spacing: 10
                        QQC.BusyIndicator { running: Autostart.busy }
                        Text { text: qsTr("Scanning…"); color: Theme.subtext; font.pixelSize: 12 }
                    }

                    // empty overlay
                    ColumnLayout {
                        visible: Autostart.count === 0 && !Autostart.busy
                        anchors.centerIn: parent
                        spacing: 10
                        Kirigami.Icon {
                            Layout.alignment: Qt.AlignHCenter
                            source: "view-list-text"
                            fallback: "view-list-text"
                            isMask: true
                            color: Theme.subtext
                            Layout.preferredWidth: 48
                            Layout.preferredHeight: 48
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("No autostart entries match the current filter")
                            color: Theme.subtext
                            font.pixelSize: 13
                        }
                        ToolbarButton {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("Reload")
                            iconSource: "view-refresh"
                            onClicked: Autostart.reload()
                        }
                    }
                }
            }
        }

        // ---- entry details: full width, under the table ---------------------
        Rectangle {
            id: detailsCard
            visible: root.sel !== null
            Layout.fillWidth: true
            implicitHeight: detailsCol.implicitHeight + 28

            radius: Theme.radius
            color: Theme.card
            border.width: 1
            border.color: Theme.outline

            ColumnLayout {
                id: detailsCol
                anchors { fill: parent; margins: 14 }
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    IconBadge {
                        source: root.sel ? root.sel.icon : ""
                        fallbackIcon: "application-x-executable"
                        size: 34
                        Layout.preferredWidth: 34
                        Layout.preferredHeight: 34
                    }
                    Text {
                        text: root.sel ? qsTr("Entry details: %1").arg(root.sel.name) : qsTr("Entry details")
                        font.pixelSize: 16
                        font.bold: true
                        color: Theme.text
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: Theme.outline
                }

                Rectangle {
                    Layout.fillWidth: true
                    implicitHeight: fields.implicitHeight + 24
                    radius: Theme.radiusSmall
                    color: Theme.panel
                    border.width: 1
                    border.color: Theme.outline

                    ColumnLayout {
                        id: fields
                        anchors { fill: parent; margins: 12 }
                        spacing: 10

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            Text {
                                text: qsTr("Command:")
                                font.pixelSize: 13
                                font.bold: true
                                color: Theme.text
                                Layout.preferredWidth: 92
                            }
                            Chip { text: root.sel ? root.sel.exec : ""; maxWidth: 560 }
                            Item { Layout.fillWidth: true }
                            ToolbarButton {
                                visible: root.sel && root.sel.editable
                                text: qsTr("Edit entry")
                                iconSource: "document-edit"
                                onClicked: root.openEdit()
                            }
                            ToolbarButton {
                                visible: root.sel && root.sel.deletable
                                text: qsTr("Delete entry")
                                iconSource: "edit-delete"
                                destructive: true
                                onClicked: deleteDialog.open()
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            Text {
                                text: qsTr("Source:")
                                font.pixelSize: 13
                                font.bold: true
                                color: Theme.text
                                Layout.preferredWidth: 92
                            }
                            Text {
                                text: root.sel ? root.sourceLabel(root.sel.source) : ""
                                font.pixelSize: 13
                                color: Theme.text
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                visible: root.sel !== null
                                text: root.sel && root.sel.enabled ? qsTr("Autostart enabled") : qsTr("Autostart disabled")
                                font.pixelSize: 12
                                color: root.sel && root.sel.enabled ? Theme.success : Theme.subtext
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            Text {
                                text: qsTr("Path:")
                                font.pixelSize: 13
                                font.bold: true
                                color: Theme.text
                                Layout.preferredWidth: 92
                            }
                            Chip {
                                text: root.sel ? root.shortPath(root.sel.path) : ""
                                maxWidth: 560
                            }
                            Item { Layout.fillWidth: true }
                            ToolbarButton {
                                text: qsTr("Copy path")
                                iconSource: "edit-copy"
                                onClicked: root.report(App.copyToClipboard(root.sel ? root.sel.path : ""),
                                                       qsTr("Path copied"))
                            }
                        }

                        RowLayout {
                            visible: root.sel && root.sel.source === "systemd"
                            Layout.fillWidth: true
                            spacing: 14
                            Text {
                                text: qsTr("Unit:")
                                font.pixelSize: 13
                                font.bold: true
                                color: Theme.text
                                Layout.preferredWidth: 92
                            }
                            Chip { text: root.sel ? root.sel.unit : ""; maxWidth: 560 }
                            Item { Layout.fillWidth: true }
                        }
                    }
                }
            }
        }
    }

    // ---- toast --------------------------------------------------------------
    Toast {
        id: toast
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 16
    }

    // ---- add / edit dialog --------------------------------------------------
    FormDialog {
        id: entryDialog
        parent: root
        property int editIndex: -1
        iconSource: "list-add"
        confirmLabel: qsTr("Add")
        initialFocus: dlgName

        onConfirm: {
            const name = dlgName.text
            const exec = dlgExec.text
            const comment = dlgComment.text
            const icon = dlgIcon.text
            let err
            if (entryDialog.editIndex < 0) err = Autostart.add(name, exec, comment, icon)
            else err = Autostart.updateEntry(entryDialog.editIndex, name, exec, comment, icon)
            report(err, entryDialog.editIndex < 0 ? qsTr("Entry added") : qsTr("Entry updated"))
            if (!err) { clearSelection(); close() }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4
            Text { text: qsTr("Name"); font.pixelSize: 12; color: Theme.subtext }
            QQC.TextField {
                id: dlgName
                Layout.fillWidth: true
                placeholderText: qsTr("My launcher")
                color: Theme.text
                onAccepted: entryDialog.confirm()
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4
            Text { text: qsTr("Command"); font.pixelSize: 12; color: Theme.subtext }
            QQC.TextField {
                id: dlgExec
                Layout.fillWidth: true
                placeholderText: qsTr("/usr/bin/some-app --start")
                font: Theme.mono
                color: Theme.text
                onAccepted: entryDialog.confirm()
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4
            Text { text: qsTr("Comment (optional)"); font.pixelSize: 12; color: Theme.subtext }
            QQC.TextField {
                id: dlgComment
                Layout.fillWidth: true
                placeholderText: qsTr("Shown in the desktop entry")
                color: Theme.text
                onAccepted: entryDialog.confirm()
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Text { text: qsTr("Icon name or path (optional)"); font.pixelSize: 12; color: Theme.subtext }
                QQC.TextField {
                    id: dlgIcon
                    Layout.fillWidth: true
                    placeholderText: qsTr("firefox")
                    color: Theme.text
                    onAccepted: entryDialog.confirm()
                }
            }
            IconBadge {
                source: dlgIcon.text
                fallbackIcon: "application-x-executable"
                size: 40
                Layout.preferredWidth: 40
                Layout.preferredHeight: 40
                Layout.alignment: Qt.AlignBottom
            }
        }
    }

    // ---- delete confirmation ------------------------------------------------
    FormDialog {
        id: deleteDialog
        parent: root
        destructive: true
        iconSource: "edit-delete"
        titleText: qsTr("Delete autostart entry?")
        confirmLabel: qsTr("Delete")
        bodyText: root.sel
            ? qsTr("“%1” will be removed from ~/.config/autostart. The application itself is not affected.").arg(root.sel.name)
            : ""
        initialFocus: null

        onConfirm: {
            const i = entryList.currentIndex
            report(Autostart.remove(i), qsTr("Entry deleted"))
            clearSelection()
            close()
        }
    }
}

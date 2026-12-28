import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// journald browser over `journalctl -o json`.
// Mockup 05 additions (docs/EXPANSION_PLAN.md): SeverityCards (priorityCounts),
// since-preset SelectField (sincePresets()), live/pause SwitchPill (follow),
// right-side JournalDetailPanel (detailAt + copyToClipboard).
Item {
    id: root

    property int selectedPriority: -1   // index into prioList (-1 = all)
    property int selectedRow: -1         // row index for detail panel (-1 = closed)

    readonly property var prioList: [
        { v: -1, label: qsTr("All"), tint: Theme.subtext },
        { v: 2,  label: qsTr("≤ error"),   tint: Theme.danger },
        { v: 3,  label: qsTr("≤ warning"), tint: Theme.warning },
        { v: 4,  label: qsTr("≤ notice"),  tint: Theme.accent },
        { v: 6,  label: qsTr("≤ info"),    tint: Theme.subtext },
        { v: 7,  label: "debug",           tint: Theme.subtext }
    ]

    function prioColor(p) {
        if (p <= 2) return Theme.danger
        if (p <= 4) return Theme.warning
        return Theme.subtext
    }

    function notifyError(err) {
        if (err === undefined || err === null || String(err).length === 0) return
        toast.text = String(err)
        toast.tone = Theme.danger
        toast.opacity = 1
        toastTimer.restart()
    }

    function applyFilters() {
        const sel = prioList[selectedPriority >= 0 ? selectedPriority : 0]
        Journal.priority = sel.v < 0 ? "" : String(sel.v)
    }

    Timer { id: toastTimer; interval: 5000; onTriggered: toast.opacity = 0 }

    Connections {
        target: Journal
        function onLoaded() {
            if (Journal.lastError.length > 0) notifyError(Journal.lastError)
            // Clear detail selection when model is reloaded
            root.selectedRow = -1
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.pageMargin
        anchors.rightMargin: Theme.pageMargin
        anchors.topMargin: Theme.pageMargin
        anchors.bottomMargin: 12
        spacing: 12

        // ---- header + actions -------------------------------------------------
        PageHeader {
            title: qsTr("Event Log")
            subtitle: qsTr("systemd journald · %1 entries").arg(Journal.count)
            actionsData: [reloadButton, exportButton, livePill]
        }

        QQC.Button {
            id: reloadButton
            text: qsTr("Reload")
            icon.name: "view-refresh"
            highlighted: true
            enabled: !Journal.busy
            onClicked: Journal.reload()
        }
        QQC.Button {
            id: exportButton
            text: qsTr("Export…")
            icon.name: "document-save"
            enabled: !Journal.busy && Journal.count > 0
            onClicked: exportDialog.open()
        }
        // live/pause pill
        RowLayout {
            id: livePill
            spacing: 6
            SwitchPill {
                checked: Journal.follow
                onToggled: (on) => { Journal.follow = on }
            }
            Text {
                text: Journal.follow ? qsTr("Live") : qsTr("Paused")
                font.pixelSize: 12; color: Theme.subtext
            }
        }

        // ---- severity cards (mockup 05, from Journal.priorityCounts) -----------
        SeverityCards {
            Layout.fillWidth: true
            onPicked: (pName) => {
                // pName = "" clears filter; otherwise set priority name.
                // journalctl --priorities accepts level names: emerg…debug.
                Journal.priority = pName
                Journal.reload()
            }
        }

        // ---- filter bar -------------------------------------------------------
        Rectangle {
            Layout.fillWidth: true
            radius: Theme.radius
            color: Theme.card
            border.color: Theme.outline
            border.width: 1
            implicitHeight: filterGrid.implicitHeight + 20

            GridLayout {
                id: filterGrid
                anchors.fill: parent
                anchors.margins: 10
                columns: 4
                columnSpacing: 10
                rowSpacing: 8

                Text { text: qsTr("Search"); color: Theme.subtext; font.pixelSize: 12 }
                QQC.TextField {
                    id: grepField
                    Layout.fillWidth: true
                    placeholderText: qsTr("text in messages…")
                    font.pixelSize: 12; color: Theme.text
                    onAccepted: { Journal.grep = text; Journal.reload() }
                }
                Text { text: qsTr("Unit"); color: Theme.subtext; font.pixelSize: 12 }
                QQC.TextField {
                    id: unitField
                    Layout.fillWidth: true
                    placeholderText: qsTr("e.g. systemd-journald")
                    font.pixelSize: 12; color: Theme.text
                    onAccepted: { Journal.unit = text; Journal.reload() }
                }

                Text { text: qsTr("Since"); color: Theme.subtext; font.pixelSize: 12 }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    QQC.TextField {
                        id: sinceField
                        Layout.fillWidth: true
                        placeholderText: qsTr("today | -2h | 2026-12-25")
                        font.pixelSize: 12; color: Theme.text
                        text: Journal.since
                        onAccepted: { Journal.since = text; Journal.reload() }
                    }
                    // sincePresets: QVariantList of {value, key} maps.
                    // SelectField expects model: [{value, label}].
                    SelectField {
                        Layout.preferredWidth: 110
                        model: Journal.sincePresets().map(o => ({
                            value: String(o.value ?? ""),
                            label: String(o.key ?? o.value ?? "")
                        }))
                        currentValue: Journal.since
                        fallbackLabel: qsTr("Since app start")
                        onPicked: (v) => {
                            sinceField.text = v
                            Journal.since = v
                            Journal.reload()
                        }
                    }
                }

                Text { text: qsTr("Priority"); color: Theme.subtext; font.pixelSize: 12 }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: root.prioList
                        QQC.Button {
                            required property int index
                            required property var modelData
                            text: modelData.label
                            font.pixelSize: 11
                            checkable: true
                            checked: root.selectedPriority === index
                            highlighted: checked
                            onClicked: {
                                root.selectedPriority = index
                                applyFilters()
                                Journal.reload()
                            }
                        }
                    }
                }

                Text { text: qsTr("Limit"); color: Theme.subtext; font.pixelSize: 12 }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    QQC.Slider {
                        id: limitSlider
                        Layout.fillWidth: true
                        from: 100; to: 2000; stepSize: 100
                        value: Journal.limit
                        onMoved: { Journal.limit = value }
                    }
                    Text { text: String(limitSlider.value); color: Theme.text; font.pixelSize: 12; Layout.preferredWidth: 42 }
                    QQC.CheckBox {
                        id: userOnlyBox
                        text: qsTr("current user only")
                        checked: Journal.userOnly
                        font.pixelSize: 12
                        onClicked: { Journal.userOnly = checked; Journal.reload() }
                    }
                }
                Item { Layout.columnSpan: 2 }
                QQC.Button {
                    Layout.columnSpan: 2
                    text: qsTr("Clear filters")
                    flat: true
                    font.pixelSize: 12
                    onClicked: {
                        grepField.text = ""; unitField.text = ""; sinceField.text = ""
                        root.selectedPriority = 0
                        userOnlyBox.checked = false
                        Journal.grep = ""; Journal.unit = ""; Journal.since = ""
                        Journal.userOnly = false; Journal.priority = ""
                        Journal.reload()
                    }
                }
            }
        }

        // ---- entries list + detail panel (side-by-side, mockup 05) -------------
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 200
            spacing: Theme.gridSpacing

            QQC.Frame {
                Layout.fillWidth: true
                Layout.fillHeight: true
                padding: 4
                background: Rectangle { radius: Theme.radius; color: "transparent" }

                ListView {
                    id: entryList
                    anchors.fill: parent
                    model: Journal
                    spacing: 2
                    clip: true
                    reuseItems: true
                    boundsBehavior: Flickable.StopAtBounds
                    QQC.ScrollBar.vertical: QQC.ScrollBar {}

                    delegate: Rectangle {
                        required property int index
                        required property string time
                        required property int priority
                        required property string priorityName
                        required property string unit
                        required property string message
                        required property string host
                        width: entryList.width
                        height: msgText.implicitHeight + 16
                        radius: 6
                        color: root.selectedRow === index ? Qt.alpha(Theme.accent, 0.12)
                             : index % 2 === 1 ? Theme.panel : "transparent"
                        Behavior on color { ColorAnimation { duration: Theme.animMs } }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 10; anchors.rightMargin: 10
                            spacing: 10
                            Text {
                                text: time; color: Theme.subtext
                                font.family: "monospace"; font.pixelSize: 11
                                Layout.preferredWidth: 150; Layout.alignment: Qt.AlignTop
                            }
                            Rectangle {
                                Layout.alignment: Qt.AlignTop
                                Layout.preferredWidth: 64; height: 18; radius: 9
                                visible: priority <= 4
                                color: Qt.alpha(root.prioColor(priority), 0.18)
                                border.color: Qt.alpha(root.prioColor(priority), 0.5)
                                border.width: 1
                                Text { anchors.centerIn: parent; text: priorityName
                                    color: root.prioColor(priority); font.pixelSize: 10 }
                            }
                            Text {
                                Layout.alignment: Qt.AlignTop
                                visible: unit && unit.length > 0
                                text: unit; color: Theme.accent; font.pixelSize: 11
                                Layout.preferredWidth: 160; elide: Text.ElideRight
                            }
                            Text {
                                id: msgText
                                Layout.fillWidth: true; text: message
                                color: priority <= 3 ? Theme.danger : Theme.text
                                font.pixelSize: 12; wrapMode: Text.Wrap
                            }
                        }

                        // Left-click: select for detail panel.
                        MouseArea {
                            anchors.fill: parent
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            onClicked: (mouse) => {
                                if (mouse.button === Qt.LeftButton) {
                                    root.selectedRow = (root.selectedRow === index) ? -1 : index
                                } else {
                                    ctxMenu.popup()
                                }
                            }
                            QQC.Menu {
                                id: ctxMenu
                                QQC.MenuItem {
                                    text: qsTr("Filter by this unit")
                                    enabled: unit && unit.length > 0
                                    onTriggered: { unitField.text = unit; Journal.unit = unit; Journal.reload() }
                                }
                                QQC.MenuItem {
                                    text: qsTr("Copy message")
                                    onTriggered: App.copyToClipboard(message)
                                }
                            }
                        }
                    }
                }

                RowLayout {
                    visible: Journal.busy
                    anchors.bottom: parent.bottom
                    anchors.horizontalCenter: parent.horizontalCenter
                    QQC.BusyIndicator { Layout.preferredHeight: 18; Layout.preferredWidth: 18 }
                    Text { text: qsTr("Reading journal…"); color: Theme.subtext; font.pixelSize: 11 }
                }
                Text {
                    anchors.centerIn: parent
                    visible: entryList.count === 0 && !Journal.busy
                    text: qsTr("No entries match the filters.")
                    color: Theme.subtext; font.pixelSize: 12
                }
            }

            // Detail panel — shown when a row is selected (§1.1 mockup 05).
            JournalDetailPanel {
                id: detailPanel
                visible: root.selectedRow >= 0
                rowIndex: root.selectedRow
                Layout.preferredWidth: visible ? 340 : 0
                Layout.fillHeight: true
                Behavior on Layout.preferredWidth { NumberAnimation { duration: Theme.animMs } }
            }
        }
    }

    // ---- toast --------------------------------------------------------------
    Rectangle {
        id: toast
        property string text: ""
        property color tone: Theme.danger
        anchors.bottom: parent.bottom; anchors.bottomMargin: 16
        anchors.horizontalCenter: parent.horizontalCenter
        width: toastLabel.implicitWidth + 28; height: 34
        radius: Theme.radiusSmall; color: Theme.card
        border.color: toast.tone; border.width: 1
        opacity: 0; z: 100
        Behavior on opacity { NumberAnimation { duration: 220 } }
        Text {
            id: toastLabel
            anchors.centerIn: parent; text: toast.text
            color: toast.tone; font.pixelSize: 12
        }
    }

    // ---- export dialog ------------------------------------------------------
    QQC.Dialog {
        id: exportDialog
        title: qsTr("Export journal")
        modal: true
        standardButtons: QQC.Dialog.Ok | QQC.Dialog.Cancel
        x: (root.width - width) / 2
        y: (root.height - height) / 3

        ColumnLayout {
            spacing: 10; width: 380
            Text { text: qsTr("File name (saved under Documents):"); color: Theme.text; font.pixelSize: 12 }
            QQC.TextField {
                id: exportName
                Layout.fillWidth: true; text: "journal-export.json"
                font.pixelSize: 12; color: Theme.text
            }
            Text {
                text: qsTr("The export contains %1 entries matching current filters.").arg(Journal.count)
                color: Theme.subtext; font.pixelSize: 11; wrapMode: Text.WordWrap
            }
        }
        onAccepted: {
            const dest = App.documentsPath() + "/" + exportName.text
            const err = Journal.exportToFile(dest)
            notifyError(err)
            if (err === undefined || String(err).length === 0) {
                toast.text = qsTr("Exported to %1").arg(dest)
                toast.tone = Theme.success
                toast.opacity = 1
                toastTimer.restart()
            }
            close()
        }
    }
}

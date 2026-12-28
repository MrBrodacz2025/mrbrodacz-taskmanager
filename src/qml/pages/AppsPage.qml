import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// Installed-applications page — mockup 06 (docs/EXPANSION_PLAN.md §1.1, §5.7).
// Reads Packages model (rpm + flatpak inventory, security advisory count).
// Removal: checkRemoval() → removalChecked signal → ConfirmRemoveDialog → Polkit dnf.remove.
// The model is class E: refresh on page load only, never on a start-up timer.
Flickable {
    id: root

    property int selectedRow: -1
    property string toast: ""
    property string toastTone: Theme.danger
    // Pending removal state filled by Packages.removalChecked signal.
    property string pendingName: ""
    property int    pendingDeps: 0
    property var    pendingList: []

    Component.onCompleted: Packages.refresh()

    contentHeight: col.height + 2 * Theme.pageMargin
    boundsBehavior: Flickable.DragOverBounds
    clip: true

    // Handle removal-check results from the model.
    Connections {
        target: Packages
        function onRemovalChecked(name, ok, dependentCount, dependents) {
            if (!ok) {
                root.toast = qsTr("Removal check failed: %1").arg(name)
                root.toastTone = Theme.danger
                toastTimer.restart()
                return
            }
            root.pendingName  = name
            root.pendingDeps  = dependentCount
            root.pendingList  = dependents
            removeDialog.open()
        }
    }

    // Handle Polkit job results for dnf.remove.
    Connections {
        target: Polkit
        function onCompleted(id, ok, message) {
            if (id !== "dnf.remove") return
            root.toast = ok ? qsTr("Package removed successfully") : message
            root.toastTone = ok ? Theme.success : Theme.danger
            toastTimer.restart()
            if (ok) { Packages.refresh(); root.selectedRow = -1 }
        }
    }

    Timer {
        id: toastTimer
        interval: 5000
        onTriggered: root.toast = ""
    }

    ColumnLayout {
        id: col
        x: Theme.pageMargin
        y: Theme.pageMargin
        width: root.width - 2 * Theme.pageMargin
        spacing: Theme.gridSpacing

        // ---- header -----------------------------------------------------------
        PageHeader {
            title: qsTr("Installed Apps")
            subtitle: qsTr("%1 RPM + %2 Flatpak packages").arg(Packages.totalInstalled)
                .arg(Packages.flatpakCount)
            actionsData: [appsRefreshBtn]
        }

        ToolbarButton {
            id: appsRefreshBtn
            text: qsTr("Refresh")
            iconSource: "view-refresh"
            enabled: !Packages.busy
            onClicked: Packages.refresh()
        }

        // ---- summary StatCards ------------------------------------------------
        Row {
            Layout.fillWidth: true
            spacing: Theme.gridSpacing

            StatCard {
                width: Math.floor((parent.width - Theme.gridSpacing) / 3)
                title: qsTr("Total packages")
                valueText: String(Packages.totalInstalled)
                subText: qsTr("RPM + Flatpak")
            }
            StatCard {
                width: Math.floor((parent.width - Theme.gridSpacing) / 3)
                title: qsTr("Flatpak")
                valueText: String(Packages.flatpakCount)
            }
            StatCard {
                width: Math.floor((parent.width - Theme.gridSpacing) / 3)
                title: qsTr("Security updates")
                valueText: Packages.securityUpdates > 0 ? String(Packages.securityUpdates) : "0"
                valueColor: Packages.securityUpdates > 0 ? Theme.warning : Theme.subtext
                subText: Packages.checkingUpdates
                    ? qsTr("checking…")
                    : Packages.lastCheckEpoch > 0
                        ? qsTr("last check: %1").arg(
                              new Date(Packages.lastCheckEpoch * 1000).toLocaleDateString(Qt.locale(), "yyyy-MM-dd HH:mm"))
                        : qsTr("not checked")
                contentData: [checkUpdateBtn]

                ToolbarButton {
                    id: checkUpdateBtn
                    text: qsTr("Check updates")
                    iconSource: "view-refresh"
                    enabled: !Packages.checkingUpdates && !Packages.busy
                    onClicked: Packages.checkUpdates()
                }
            }
        }

        // lastError from scan
        Text {
            visible: Packages.lastError.length > 0
            text: Packages.lastError
            font.pixelSize: 11; color: Theme.danger; Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }

        // ---- filter toolbar ---------------------------------------------------
        Rectangle {
            Layout.fillWidth: true
            radius: Theme.radius
            color: Theme.card
            border.width: 1
            border.color: Theme.outline
            implicitHeight: filterRow.implicitHeight + 16

            RowLayout {
                id: filterRow
                anchors { fill: parent; leftMargin: 10; rightMargin: 10; topMargin: 8; bottomMargin: 8 }
                spacing: 10

                SearchField {
                    Layout.fillWidth: true
                    placeholder: qsTr("Search packages…")
                    onTextChanged: Packages.filterText = text
                }

                // Origin segmented filter
                SegmentedTabs {
                    options: [
                        { value: "all",     label: qsTr("All") },
                        { value: "rpm",     label: "RPM" },
                        { value: "flatpak", label: "Flatpak" }
                    ]
                    currentValue: Packages.origin
                    onPicked: (v) => { Packages.origin = v }
                }

                // Busy indicator
                QQC.BusyIndicator {
                    visible: Packages.busy
                    Layout.preferredWidth: 20; Layout.preferredHeight: 20
                }
            }
        }

        // ---- package list + detail panel --------------------------------------
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(pkgList.contentHeight + 40, 600)
            spacing: Theme.gridSpacing

            // Package ListView with AppRow delegates.
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: Theme.radius
                color: Theme.card
                border.width: 1
                border.color: Theme.outline
                clip: true

                ListView {
                    id: pkgList
                    anchors.fill: parent
                    anchors.margins: 4
                    model: Packages
                    clip: true
                    reuseItems: true
                    boundsBehavior: Flickable.StopAtBounds
                    QQC.ScrollBar.vertical: QQC.ScrollBar {}
                    spacing: 2

                    delegate: AppRow {
                        required property int index
                        selected: root.selectedRow === index
                        onClicked: root.selectedRow = index
                    }
                }

                // Empty / loading states
                Text {
                    anchors.centerIn: parent
                    visible: pkgList.count === 0 && !Packages.busy
                    text: qsTr("No packages match the current filter.")
                    font.pixelSize: 12; color: Theme.subtext
                }
                RowLayout {
                    visible: Packages.busy && pkgList.count === 0
                    anchors.centerIn: parent
                    QQC.BusyIndicator { Layout.preferredWidth: 20; Layout.preferredHeight: 20 }
                    Text { text: qsTr("Scanning packages…"); font.pixelSize: 12; color: Theme.subtext }
                }
            }

            // Detail panel for the selected package.
            AppDetailPanel {
                id: appDetail
                visible: root.selectedRow >= 0
                viewIndex: root.selectedRow
                removeBlocked: Polkit.busy
                Layout.preferredWidth: visible ? 340 : 0
                Layout.fillHeight: true
                Behavior on Layout.preferredWidth { NumberAnimation { duration: Theme.animMs } }
            }
        }

        Item { Layout.preferredHeight: Theme.pageMargin }
    }

    // ---- confirm-removal dialog -----------------------------------------------
    ConfirmRemoveDialog {
        id: removeDialog
        pkgName: root.pendingName
        dependentCount: root.pendingDeps
        dependents: root.pendingList
        onRemoveRequested: (name) => {
            // PolkitRunner validator: args[0] must be "remove", the rest package names.
            const err = Polkit.start("dnf.remove", ["remove", name])
            if (err.length > 0) {
                root.toast = err; root.toastTone = Theme.danger
                toastTimer.restart()
            }
        }
    }

    // ---- inline toast ---------------------------------------------------------
    Rectangle {
        anchors { bottom: parent.bottom; bottomMargin: 16; horizontalCenter: parent.horizontalCenter }
        width: toastLbl.implicitWidth + 28; height: 34
        radius: Theme.radiusSmall
        color: Theme.card
        border.width: 1; border.color: root.toastTone
        visible: root.toast.length > 0; z: 100
        Text {
            id: toastLbl
            anchors.centerIn: parent
            text: root.toast; color: root.toastTone; font.pixelSize: 12
        }
    }
}

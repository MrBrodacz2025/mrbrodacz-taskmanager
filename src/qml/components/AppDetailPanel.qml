import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Detail panel for one installed package (mockup 06, docs/EXPANSION_PLAN.md).
// Shows all fields from Packages.detailsAt(viewIndex) and provides a "Remove"
// action that triggers removalChecked() before confirming.
Rectangle {
    id: root
    // Set by the page when a row is selected (-1 = nothing selected → hidden).
    property int viewIndex: -1
    // Populated from Packages.detailsAt(viewIndex) on index change.
    property var details: ({})
    // Set externally when the Remove button should be disabled (e.g. polkit busy).
    property bool removeBlocked: false
    signal removeRequested(string name)

    function reload() {
        details = viewIndex >= 0 ? Packages.detailsAt(viewIndex) : ({})
    }
    onViewIndexChanged: reload()

    radius: Theme.radius
    color: Theme.card
    border.width: 1
    border.color: Theme.outline
    implicitHeight: col.implicitHeight + 28
    implicitWidth: 340
    visible: viewIndex >= 0 && String(details.name ?? "").length > 0

    readonly property string pkgName:    String(details.name    ?? "")
    readonly property string pkgVersion: String(details.version ?? "")
    readonly property string pkgArch:    String(details.arch    ?? "")
    readonly property string pkgOrigin:  String(details.origin  ?? "rpm")
    readonly property string pkgSummary: String(details.summary ?? "")
    readonly property string sizeText: {
        const kb = Number(details.sizeKb ?? 0)
        return kb > 0 ? App.fmtBytes(kb * 1024) : "—"
    }
    readonly property string installDate: {
        const epoch = Number(details.installEpoch ?? 0)
        if (epoch <= 0) return "—"
        const d = new Date(epoch * 1000)
        return d.toLocaleDateString(Qt.locale(), "yyyy-MM-dd")
    }

    ColumnLayout {
        id: col
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
        spacing: 8

        // ---- title row -------------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Kirigami.Icon {
                Layout.preferredWidth: 28; Layout.preferredHeight: 28
                source: root.pkgOrigin === "flatpak" ? "application-x-flatpak" : "package-x-generic"
                fallback: "package-x-generic"
                isMask: true
                color: root.pkgOrigin === "flatpak" ? Theme.wifiColor : Theme.accent
            }
            Text {
                text: root.pkgName
                font.pixelSize: 14; font.bold: true; color: Theme.text
                Layout.fillWidth: true; elide: Text.ElideRight
            }
            Badge {
                text: root.pkgOrigin === "flatpak" ? "Flatpak" : "RPM"
                tint: root.pkgOrigin === "flatpak" ? Theme.wifiColor : Theme.subtext
            }
        }

        // summary
        Text {
            visible: root.pkgSummary.length > 0
            text: root.pkgSummary
            font.pixelSize: 12; color: Theme.subtext
            Layout.fillWidth: true; wrapMode: Text.WordWrap
        }

        // metadata KV rows
        KVRow { label: qsTr("Version"); value: root.pkgVersion }
        KVRow { label: qsTr("Architecture"); value: root.pkgArch.length > 0 ? root.pkgArch : "—" }
        KVRow { label: qsTr("Installed size"); value: root.sizeText }
        KVRow { label: qsTr("Install date"); value: root.installDate }

        // ---- actions ---------------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 6
            spacing: 8

            Item { Layout.fillWidth: true }

            // "Copy name" — real clipboard action via App.copyToClipboard
            ToolbarButton {
                text: qsTr("Copy name")
                iconSource: "edit-copy"
                onClicked: App.copyToClipboard(root.pkgName)
            }

            // "Remove" — triggers checkRemoval() before showing dialog.
            // Disabled for flatpak (removal handled via flatpak CLI by user).
            ToolbarButton {
                text: qsTr("Remove")
                iconSource: "edit-delete"
                destructive: true
                enabled: root.pkgOrigin === "rpm" && !root.removeBlocked
                onClicked: Packages.checkRemoval(root.pkgName)
            }
        }
    }
}

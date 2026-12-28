import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// Confirmation dialog shown after Packages.removalChecked() arrives (mockup 06,
// docs/EXPANSION_PLAN.md §5.7). The caller page opens it when the signal fires.
// Removing calls Polkit.start("dnf.remove", …) — the page owns the Polkit
// instance and handles completed() to show a Toast.
FormDialog {
    id: root
    property string pkgName: ""
    property int dependentCount: 0
    property var dependents: []
    // When true the package has dependents → dialog shows a stronger warning.
    property bool hasDependents: dependentCount > 0

    titleText: qsTr("Remove package")
    confirmLabel: qsTr("Remove")
    cancelLabel: qsTr("Cancel")
    destructive: true
    iconSource: "dialog-warning"

    bodyText: hasDependents
        ? qsTr("%1 has %2 dependent packages. Removing it will also remove them.")
              .arg(pkgName).arg(dependentCount)
        : qsTr("Remove %1? This action cannot be undone from this dialog.").arg(pkgName)

    // Extra content: list up to 8 dependents (capped to keep the dialog short).
    form: ColumnLayout {
        spacing: 6
        visible: root.dependentCount > 0
        Layout.fillWidth: true

        Text {
            visible: root.dependents.length > 0
            text: qsTr("Dependent packages (%1):").arg(Math.min(root.dependentCount, root.dependents.length))
            font.pixelSize: 12; font.bold: true; color: Theme.warning
            Layout.fillWidth: true
        }
        Repeater {
            model: root.dependents.slice(0, 8)
            delegate: RowLayout {
                required property var modelData
                Layout.fillWidth: true
                spacing: 6
                Rectangle {
                    Layout.preferredWidth: 4; Layout.preferredHeight: 4
                    radius: 2; color: Theme.warning
                }
                Text {
                    text: String(modelData)
                    font.family: "monospace"; font.pixelSize: 11; color: Theme.text
                    Layout.fillWidth: true; elide: Text.ElideRight
                }
            }
        }
        Text {
            visible: root.dependentCount > 8
            text: qsTr("… and %1 more").arg(root.dependentCount - 8)
            font.pixelSize: 11; color: Theme.subtext
        }
    }

    // When the user confirms, emit removeRequested so the page calls Polkit.
    // The dialog closes itself after confirm().
    onConfirm: {
        root.removeRequested(root.pkgName)
        root.close()
    }
    signal removeRequested(string name)
}

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Power-profile card (mockup 03, docs/EXPANSION_PLAN.md §4).
// Bound to one entry from Power.profiles: {profile, driver}.
// "Apply" calls Power.applyProfile(name) — the signal lets the page own
// the result notification (operationFinished) without a dead button.
Rectangle {
    id: root
    property string profileName: ""
    property string driverName: ""
    property bool active: false
    property bool busy: false

    signal applyRequested(string profile)

    readonly property var iconMap: ({
        "power-saver":  "battery",
        "balanced":     "speedometer",
        "performance":  "rocket"
    })

    radius: Theme.radius
    color: active ? Qt.alpha(Theme.accent, 0.10) : Theme.card
    border.width: active ? 2 : 1
    border.color: active ? Theme.accent : Theme.outline
    implicitHeight: cardCol.implicitHeight + 28
    implicitWidth: 240
    Behavior on border.color { ColorAnimation { duration: Theme.animMs } }

    ColumnLayout {
        id: cardCol
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Kirigami.Icon {
                Layout.preferredWidth: 22; Layout.preferredHeight: 22
                source: root.iconMap[root.profileName] ?? "speedometer"
                fallback: "speedometer"
                isMask: true
                color: active ? Theme.accent : Theme.subtext
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Text {
                    text: root.profileName.charAt(0).toUpperCase() + root.profileName.slice(1)
                    font.pixelSize: 15; font.bold: true; color: Theme.text
                }
                Text {
                    visible: root.driverName.length > 0
                    text: root.driverName
                    font.pixelSize: 11; color: Theme.subtext
                }
            }
            // Active badge
            Badge {
                visible: root.active
                text: qsTr("Active")
                tint: Theme.success
            }
        }

        // Apply button (disabled when already active or busy)
        ToolbarButton {
            text: root.active ? qsTr("In use") : qsTr("Apply")
            enabled: !root.active && !root.busy
            primary: !root.active
            Layout.alignment: Qt.AlignRight
            onClicked: root.applyRequested(root.profileName)
        }
    }
}

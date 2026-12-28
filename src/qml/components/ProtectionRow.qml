import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// One security-posture row (mockup 04, docs/EXPANSION_PLAN.md §4).
// Tri-state: ok=true  → success dot;  ok=false → danger dot;
//           known=false (null/unknown) → subtext dot + "unknown" label.
// The row is read-only; there is intentionally no toggle — the app never
// enables or disables a protection (owner rule).
Rectangle {
    id: root
    property string title: ""
    property string detail: ""       // e.g. "Enforcing", "active (public zone)"
    property bool   known: true
    property bool   ok: true
    property string hint: ""

    radius: Theme.radiusSmall
    color: Theme.card
    border.width: 1
    border.color: Theme.outline
    implicitHeight: row.implicitHeight + 24
    implicitWidth: 320

    RowLayout {
        id: row
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
        spacing: 12

        // status dot
        Rectangle {
            Layout.preferredWidth: 10; Layout.preferredHeight: 10
            radius: 5
            color: !root.known ? Theme.subtext : (root.ok ? Theme.success : Theme.danger)
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Text {
                text: root.title
                font.pixelSize: 13; font.bold: true; color: Theme.text
                Layout.fillWidth: true; elide: Text.ElideRight
            }
            Text {
                visible: root.detail.length > 0
                text: !root.known
                    ? qsTr("Unknown — cannot be read without root access")
                    : root.detail
                font.pixelSize: 12; color: Theme.subtext
                Layout.fillWidth: true; wrapMode: Text.WordWrap
            }
            Text {
                visible: root.hint.length > 0
                text: root.hint
                font.pixelSize: 11; color: Theme.subtext; opacity: 0.75
                Layout.fillWidth: true; wrapMode: Text.WordWrap
            }
        }

        // summary badge (Protected / Off / Unknown)
        Badge {
            text: !root.known ? qsTr("Unknown") : (root.ok ? qsTr("Protected") : qsTr("Off"))
            tint: !root.known ? Theme.subtext : (root.ok ? Theme.success : Theme.danger)
        }
    }
}

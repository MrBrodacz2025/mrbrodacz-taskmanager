import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Shared fallback for any value that has no real source on this host
// (docs/EXPANSION_PLAN.md §4). It renders the *reason* — never a placeholder
// number. `hint` optionally explains how to enable the source, and the default
// content slot holds a real control (link/button) when one exists. Bind the
// text to a live -1 / null sentinel from a collector; the component itself must
// not invent data. Palette follows Theme so it stays on-brand in dark and light.
Rectangle {
    id: root

    property string title: ""
    property string reason: ""
    property string hint: ""
    property string iconSource: "help-about"
    // Optional action controls (e.g. a ToolbarButton "Open KDE Settings").
    default property alias actions: actionsRow.data

    radius: Theme.radius
    color: Theme.card
    border.width: 1
    border.color: Theme.outline
    implicitWidth: 320
    implicitHeight: outer.implicitHeight + 24

    RowLayout {
        id: outer
        anchors { fill: parent; leftMargin: 12; rightMargin: 12; topMargin: 12; bottomMargin: 12 }
        spacing: 12

        Kirigami.Icon {
            Layout.alignment: Qt.AlignTop
            Layout.preferredWidth: 22
            Layout.preferredHeight: 22
            source: root.iconSource
            fallback: "dialog-information"
            isMask: true
            color: Theme.subtext
        }

        ColumnLayout {
            spacing: 3
            Layout.fillWidth: true

            Text {
                visible: root.title !== ""
                text: root.title
                font.pixelSize: 13
                font.bold: true
                color: Theme.text
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            Text {
                visible: root.reason !== ""
                text: root.reason
                font.pixelSize: 12
                color: Theme.subtext
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            Text {
                visible: root.hint !== ""
                text: root.hint
                font.pixelSize: 11
                color: Theme.subtext
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
                opacity: 0.85
            }
            // Collapses to nothing when the consumer supplies no action, so the
            // card keeps its tight height for the plain reason-only state.
            RowLayout {
                id: actionsRow
                spacing: 8
                Layout.fillWidth: true
                visible: implicitHeight > 0
            }
        }
    }
}

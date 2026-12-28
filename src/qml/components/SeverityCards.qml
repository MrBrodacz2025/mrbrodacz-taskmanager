import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// Priority-count card grid (mockup 05, docs/EXPANSION_PLAN.md).
// Binds to Journal.priorityCounts: {"emerg":0,"alert":0,"crit":0,"err":N,…}.
// Clicking a card emits picked(priorityName) so the page can set Journal.priority.
ColumnLayout {
    id: root
    signal picked(string priorityName)

    // Display order and label + tint per journald priority name.
    readonly property var levels: [
        { key: "emerg",   label: "Emergency", tint: Theme.danger  },
        { key: "alert",   label: "Alert",     tint: Theme.danger  },
        { key: "crit",    label: "Critical",  tint: Theme.danger  },
        { key: "err",     label: "Error",     tint: Theme.warning },
        { key: "warning", label: "Warning",   tint: Theme.warning },
        { key: "notice",  label: "Notice",    tint: Theme.info    },
        { key: "info",    label: "Info",      tint: Theme.accent  },
        { key: "debug",   label: "Debug",     tint: Theme.subtext }
    ]

    // Which level is currently active (Journal.priority, "" = all).
    readonly property string currentPriority: Journal.priority

    GridLayout {
        Layout.fillWidth: true
        columns: Math.min(4, root.levels.length)
        rowSpacing: 8; columnSpacing: 8

        Repeater {
            model: root.levels
            delegate: Rectangle {
                required property var modelData
                required property int index
                property string lvl: String(modelData.key)
                property int count: Number(Journal.priorityCounts[modelData.key] ?? 0)

                Layout.fillWidth: true
                implicitHeight: inner.implicitHeight + 18
                radius: Theme.radiusSmall
                color: root.currentPriority === lvl
                    ? Qt.alpha(Theme.accent, 0.12) : Theme.card
                border.width: 1
                border.color: root.currentPriority === lvl ? Theme.accent : Theme.outline
                Behavior on border.color { ColorAnimation { duration: Theme.animMs } }
                Behavior on color { ColorAnimation { duration: Theme.animMs } }

                ColumnLayout {
                    id: inner
                    anchors { fill: parent; leftMargin: 12; rightMargin: 12; topMargin: 10; bottomMargin: 10 }
                    spacing: 3
                    Text {
                        text: modelData.label
                        font.pixelSize: 11; font.bold: true
                        font.capitalization: Font.AllUppercase
                        color: count > 0 ? modelData.tint : Theme.subtext
                    }
                    Text {
                        text: count > 0 ? String(count) : "0"
                        font: Qt.font({ family: "monospace", pixelSize: 20, bold: count > 0 })
                        color: count > 0 ? Theme.text : Theme.subtext
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    // Clicking the same card clears the filter (toggle behaviour).
                    onClicked: root.picked(root.currentPriority === parent.lvl ? "" : parent.lvl)
                }
            }
        }
    }
}

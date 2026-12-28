import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// Detail pane for one journal entry (mockup 05, docs/EXPANSION_PLAN.md).
// Reads all journald fields via Journal.detailAt(rowIndex) and shows them as
// a sorted KVRow list. "Copy" copies the message text to clipboard via App.
Rectangle {
    id: root
    // Set by the page; -1 → panel hidden.
    property int rowIndex: -1
    property var raw: ({})

    function reload() {
        raw = rowIndex >= 0 ? Journal.detailAt(rowIndex) : ({})
    }
    onRowIndexChanged: reload()

    radius: Theme.radius
    color: Theme.card
    border.width: 1
    border.color: Theme.outline
    implicitHeight: col.implicitHeight + 28
    implicitWidth: 360
    visible: rowIndex >= 0 && Object.keys(raw).length > 0

    // Build a sorted list of field entries for the KVRow repeater.
    // Skip the MESSAGE entry (shown in its own block above).
    readonly property var fieldList: {
        const entries = Object.entries(raw)
            .filter(([k]) => k !== "MESSAGE" && k !== "__REALTIME_TIMESTAMP")
            .sort(([a], [b]) => a.localeCompare(b))
        return entries
    }

    readonly property string fullMessage: String(raw.MESSAGE ?? "")

    ColumnLayout {
        id: col
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
        spacing: 6

        // ---- header row ------------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Text {
                text: qsTr("Entry details")
                font.pixelSize: 13; font.bold: true; color: Theme.text
                Layout.fillWidth: true
            }
            // Copy message button
            ToolbarButton {
                text: qsTr("Copy message")
                iconSource: "edit-copy"
                enabled: root.fullMessage.length > 0
                onClicked: App.copyToClipboard(root.fullMessage)
            }
        }

        // ---- message block ---------------------------------------------------
        Flickable {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(msgText.implicitHeight, 180)
            clip: true
            contentHeight: msgText.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            visible: root.fullMessage.length > 0

            Text {
                id: msgText
                width: parent.width
                text: root.fullMessage
                font: Qt.font({ family: "monospace", pixelSize: 12 })
                color: Theme.text
                wrapMode: Text.WordWrap
            }
        }

        // separator
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.outline }

        // ---- all raw fields as KVRows ----------------------------------------
        Repeater {
            model: root.fieldList
            delegate: KVRow {
                required property var modelData
                label: String(modelData[0] ?? "").replace(/^_+/, "").toLowerCase()
                value: String(modelData[1] ?? "")
            }
        }

        // Empty fallback
        Text {
            visible: root.fieldList.length === 0 && root.fullMessage.length === 0
            text: qsTr("No fields available for this entry")
            font.pixelSize: 12; color: Theme.subtext
        }
    }
}

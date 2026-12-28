import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// Compact event list for the Security page (mockup 04, docs/EXPANSION_PLAN.md).
// Shows the first `maxItems` rows from the current Journal model.
// The calling page is responsible for setting Journal filters and calling
// reload() before this becomes visible.
// Each row: priority colour dot + HH:MM:SS + unit (without .service suffix) + message.
Rectangle {
    id: root
    property int maxItems: 8
    property string emptyText: qsTr("No recent security events")

    radius: Theme.radius
    color: Theme.card
    border.width: 1
    border.color: Theme.outline
    implicitHeight: outerCol.implicitHeight + 28
    implicitWidth: 400

    readonly property int visibleCount: Math.min(maxItems, Math.max(0, Journal.count))
    readonly property int rowH: 30

    // Priority → colour (journald 0=emerg … 4=warning … 7=debug).
    function prioColor(p) {
        const v = Number(p)
        if (v <= 2) return Theme.danger
        if (v <= 3) return Theme.warning
        if (v <= 4) return Theme.info
        return Theme.subtext
    }

    ColumnLayout {
        id: outerCol
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
        spacing: 0

        // Section header
        RowLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: 6
            spacing: 8
            Text {
                text: qsTr("Recent events")
                font.pixelSize: 12; font.bold: true; color: Theme.subtext
                Layout.fillWidth: true
            }
            Badge {
                text: String(Journal.count)
                tint: Theme.subtext
            }
        }

        // Empty state
        Text {
            visible: root.visibleCount === 0
            text: root.emptyText
            font.pixelSize: 12; color: Theme.subtext
            Layout.fillWidth: true
            Layout.bottomMargin: 4
        }

        // Bounded-height ListView so we render at most maxItems rows.
        ListView {
            id: evList
            visible: root.visibleCount > 0
            Layout.fillWidth: true
            height: root.visibleCount * root.rowH
            interactive: false
            boundsBehavior: Flickable.StopAtBounds
            model: Journal
            clip: true
            spacing: 0

            // Hide rows beyond maxItems by limiting the list height above.
            delegate: Rectangle {
                id: evRoot
                required property int index
                required property string time
                required property int priority
                required property string unit
                required property string message

                width: evList.width
                height: root.rowH
                radius: 4
                color: index % 2 === 0 ? "transparent"
                     : (Theme.dark ? Qt.alpha(Theme.text, 0.03) : Qt.alpha(Theme.subtext, 0.05))
                visible: index < root.maxItems

                RowLayout {
                    anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                    spacing: 8
                    // priority dot
                    Rectangle {
                        Layout.preferredWidth: 7; Layout.preferredHeight: 7
                        radius: 4
                        color: root.prioColor(evRoot.priority)
                    }
                    // time — already formatted as "HH:MM:SS" by the model
                    Text {
                        text: evRoot.time
                        font.family: "monospace"; font.pixelSize: 11; color: Theme.subtext
                        Layout.preferredWidth: 62
                    }
                    // unit, strip .service/.socket suffix
                    Text {
                        text: String(evRoot.unit ?? "").replace(/\.service$|\.socket$|\.timer$/, "")
                        font.pixelSize: 11; color: Theme.accent
                        Layout.preferredWidth: 110; elide: Text.ElideRight
                    }
                    // message
                    Text {
                        text: String(evRoot.message ?? "")
                        font.pixelSize: 12; color: Theme.text
                        Layout.fillWidth: true; elide: Text.ElideRight
                    }
                }
            }
        }
    }
}

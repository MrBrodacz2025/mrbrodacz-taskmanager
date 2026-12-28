import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// Accent-coloured group header row used between sensor groups in a flat list
// (mockup 02). When the list shows multiple hwmon kinds, a SensorGroupRow
// separates each block with the chip/group name.
RowLayout {
    id: root
    property string title: ""

    Layout.fillWidth: true
    Layout.topMargin: 6
    Layout.bottomMargin: 2
    spacing: 8
    visible: root.title.length > 0

    Rectangle {
        Layout.preferredWidth: 3
        Layout.preferredHeight: 13
        radius: 2
        color: Theme.accent
    }
    Text {
        text: root.title
        font.pixelSize: 12
        font.bold: true
        font.letterSpacing: 0.6
        font.capitalization: Font.AllUppercase
        color: Theme.accent
        Layout.fillWidth: true
        elide: Text.ElideRight
    }
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 1
        color: Theme.outline
    }
}

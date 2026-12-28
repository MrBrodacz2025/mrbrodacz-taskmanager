import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// Settings row: title + description on the left, any control in the slot.
RowLayout {
    id: root
    property string title: ""
    property string description: ""
    property color titleColor: Theme.text
    default property alias content: slot.data

    Layout.fillWidth: true
    spacing: 14

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 2
        Text {
            text: root.title
            font.pixelSize: 13
            font.bold: true
            color: root.titleColor
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        Text {
            visible: root.description !== ""
            text: root.description
            font.pixelSize: 11
            color: Theme.subtext
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
    }
    RowLayout { id: slot; spacing: 10 }
}

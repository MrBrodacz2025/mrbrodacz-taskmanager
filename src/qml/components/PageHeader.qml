import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// Page heading block: title + subtitle + trailing actions slot.
RowLayout {
    id: root
    property string title: ""
    property string subtitle: ""
    property alias actionsData: actionsRow.data

    Layout.fillWidth: true
    spacing: 12

    ColumnLayout {
        spacing: 2
        Text {
            text: root.title
            font: Theme.h1
            color: Theme.text
        }
        Text {
            visible: root.subtitle !== ""
            text: root.subtitle
            font.pixelSize: 13
            color: Theme.subtext
        }
    }
    Item { Layout.fillWidth: true }
    RowLayout { id: actionsRow; spacing: 8 }
}

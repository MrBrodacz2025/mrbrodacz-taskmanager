import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// "Label .......... value" row for info panels.
RowLayout {
    id: kv
    property string label: ""
    property string value: ""
    property color valueColor: Theme.text
    Layout.fillWidth: true
    spacing: 10

    Text { text: kv.label; font.pixelSize: 12; color: Theme.subtext; elide: Text.ElideRight }
    Item { Layout.fillWidth: true }
    Text {
        text: kv.value
        font.pixelSize: 12
        color: kv.valueColor
        horizontalAlignment: Text.AlignRight
        elide: Text.ElideMiddle
    }
}

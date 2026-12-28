import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// "Label:  value" row with a fixed label column and a left-aligned value,
// used by the details panels. KVRow is the right-aligned variant.
RowLayout {
    id: info
    property string label: ""
    property string value: ""
    property color valueColor: Theme.text
    property int labelWidth: 120
    Layout.fillWidth: true
    spacing: 10

    Text {
        Layout.preferredWidth: info.labelWidth
        text: info.label
        font.pixelSize: 12
        color: Theme.subtext
        elide: Text.ElideRight
    }
    Text {
        Layout.fillWidth: true
        text: info.value
        font.pixelSize: 12
        color: info.valueColor
        elide: Text.ElideMiddle
    }
}

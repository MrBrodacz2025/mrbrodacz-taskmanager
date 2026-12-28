import QtQuick
import org.mrbrodacz.taskmanager

// Section label with a hairline divider.
Row {
    id: root
    property string text: ""
    spacing: 10
    width: parent ? parent.width : implicitWidth

    Text {
        id: label
        text: root.text.toUpperCase()
        font.pixelSize: 12
        font.bold: true
        font.letterSpacing: 1
        color: Theme.subtext
        anchors.verticalCenter: parent.verticalCenter
    }
    Rectangle {
        width: root.width - label.width - root.spacing
        height: 1
        color: Theme.outline
        anchors.verticalCenter: parent.verticalCenter
    }
}

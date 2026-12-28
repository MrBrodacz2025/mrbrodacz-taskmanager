import QtQuick
import org.mrbrodacz.taskmanager

// Monospace code chip for commands and file paths.
Rectangle {
    id: root
    property string text: ""
    property color tint: Theme.text
    property int maxWidth: 560

    visible: root.text !== ""
    implicitHeight: 28
    implicitWidth: Math.min(label.implicitWidth + 20, maxWidth)
    width: implicitWidth
    height: implicitHeight
    radius: 8
    color: Theme.dark ? "#12161C" : "#EDEFF3"
    border.width: 1
    border.color: Theme.outline

    Text {
        id: label
        anchors.centerIn: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        width: Math.min(implicitWidth, root.width - 20)
        text: root.text
        font: Qt.font({ family: "monospace", pixelSize: 12 })
        color: root.tint
        elide: Text.ElideMiddle
    }
}

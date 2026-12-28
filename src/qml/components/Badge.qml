import QtQuick
import org.mrbrodacz.taskmanager

// Small pill label for statuses (running, stopped, enabled…).
Rectangle {
    id: badge
    property string text: ""
    property color tint: Theme.accent

    radius: height / 2
    height: label.implicitHeight + 8
    width: Math.max(label.implicitWidth + 18, 40)
    color: Qt.alpha(tint, 0.16)
    border.width: 1
    border.color: Qt.alpha(tint, 0.4)

    Text {
        id: label
        anchors.centerIn: parent
        text: badge.text
        font.pixelSize: 11
        font.bold: true
        color: badge.tint
    }
}

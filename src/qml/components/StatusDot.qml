import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// Coloured dot + label, used for unit / entry status.
RowLayout {
    id: root
    property color tint: Theme.success
    property string text: ""
    property bool pulse: false
    property int dotSize: 9

    spacing: 7

    Rectangle {
        Layout.preferredWidth: root.dotSize
        Layout.preferredHeight: root.dotSize
        radius: dotSize / 2
        color: root.tint
        SequentialAnimation on scale {
            running: root.pulse
            loops: Animation.Infinite
            NumberAnimation { from: 1; to: 1.35; duration: 700; easing.type: Easing.InOutQuad }
            NumberAnimation { from: 1.35; to: 1; duration: 700; easing.type: Easing.InOutQuad }
        }
    }
    Text {
        text: root.text
        font.pixelSize: 12
        color: Theme.text
        elide: Text.ElideRight
        Layout.fillWidth: true
    }
}

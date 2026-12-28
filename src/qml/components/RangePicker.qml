import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// History window selector (30/60/120/300 s) bound to Monitor.historySeconds.
RowLayout {
    id: root
    property var options: [30, 60, 120, 300]
    spacing: 5

    Repeater {
        model: root.options
        delegate: Rectangle {
            required property int modelData
            Layout.preferredHeight: 26
            Layout.preferredWidth: lbl.implicitWidth + 18
            radius: 8
            color: Monitor.historySeconds === modelData ? Qt.alpha(Theme.accent, 0.16) : "transparent"
            border.width: 1
            border.color: Monitor.historySeconds === modelData ? Theme.accent : Theme.outline
            Behavior on color { ColorAnimation { duration: Theme.animMs } }
            Behavior on border.color { ColorAnimation { duration: Theme.animMs } }
            Text {
                id: lbl
                anchors.centerIn: parent
                text: modelData + " s"
                font.pixelSize: 11
                font.bold: Monitor.historySeconds === modelData
                color: Monitor.historySeconds === modelData ? Theme.accent : Theme.subtext
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: Monitor.historySeconds = modelData
            }
        }
    }
}

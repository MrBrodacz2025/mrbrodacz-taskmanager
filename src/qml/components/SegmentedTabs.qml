import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// Segmented pill switch, e.g. System | User services.
// options: [{ value, label }]
Rectangle {
    id: root
    property var options: []
    property alias model: root.options
    property string currentValue: ""
    property int fieldHeight: 34
    signal picked(string value)

    implicitHeight: fieldHeight
    implicitWidth: inner.implicitWidth + 8
    radius: Theme.radiusSmall
    color: Theme.dark ? "#12161C" : "#E7E9ED"
    border.width: 1
    border.color: Theme.outline

    RowLayout {
        id: inner
        anchors.fill: parent
        anchors.margins: 3
        spacing: 3

        Repeater {
            model: root.options
            delegate: Rectangle {
                required property var modelData
                readonly property bool active: modelData.value === root.currentValue

                Layout.fillHeight: true
                Layout.preferredWidth: Math.max(72, lbl.implicitWidth + 30)
                radius: Theme.radiusSmall - 3
                color: active ? Theme.accent : "transparent"
                Behavior on color { ColorAnimation { duration: Theme.animMs } }

                Text {
                    id: lbl
                    anchors.centerIn: parent
                    text: modelData.label
                    font.pixelSize: 12
                    font.bold: active
                    color: active ? "#FFFFFF" : Theme.subtext
                }
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.picked(modelData.value)
                }
            }
        }
    }
}

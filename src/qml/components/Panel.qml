import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Titled card container: icon + heading + optional header extras, then content.
Rectangle {
    id: panel
    property string title: ""
    property string iconSource: ""
    property color tint: Theme.accent
    property alias headerData: headerRight.data
    default property alias content: body.data

    radius: Theme.radius
    color: Theme.card
    border.width: 1
    border.color: Theme.outline
    implicitHeight: inner.implicitHeight + 28

    ColumnLayout {
        id: inner
        anchors { fill: parent; margins: 14 }
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Kirigami.Icon {
                source: panel.iconSource
                visible: String(source).length > 0
                Layout.preferredWidth: 20
                Layout.preferredHeight: 20
                isMask: true
                color: panel.tint
            }
            Text { text: panel.title; font.pixelSize: 15; font.bold: true; color: Theme.text; elide: Text.ElideRight; Layout.fillWidth: true }
            RowLayout { id: headerRight; spacing: 10 }
        }
        ColumnLayout { id: body; Layout.fillWidth: true; spacing: 6 }
    }
}

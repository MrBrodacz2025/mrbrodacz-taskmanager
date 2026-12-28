import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Sidebar pill row: icon + label, solid accent fill when active.
Rectangle {
    id: pill
    property bool active: false
    property bool hovered: false
    property string text: ""
    property string icon: ""
    property bool expanded: true
    property bool small: false

    radius: Theme.radiusSmall
    color: active ? Theme.accent : (hovered ? Theme.cardHover : "transparent")
    Behavior on color { ColorAnimation { duration: 140 } }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: pill.small ? 10 : 12
        anchors.rightMargin: 10
        spacing: 10
        Kirigami.Icon {
            Layout.preferredWidth: pill.small ? 17 : 21
            Layout.preferredHeight: pill.small ? 17 : 21
            source: pill.icon
            fallback: "list-symbolic"
            isMask: true
            color: pill.active ? "#FFFFFF" : Theme.subtext
        }
        Text {
            visible: pill.expanded
            text: pill.text
            Layout.fillWidth: true
            font.pixelSize: pill.small ? 13 : 14
            font.bold: pill.active
            color: pill.active ? "#FFFFFF" : Theme.text
            elide: Text.ElideRight
        }
    }
}

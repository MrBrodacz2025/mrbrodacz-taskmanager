import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Reusable collapsible navigation/section group: an uppercase header with an
// accent tick (when it holds the active item) and a chevron that toggles the
// content slot. Header styling mirrors the Sidebar group rows so grouped surfaces
// (secondary navs, settings sections) read as one system (docs/EXPANSION_PLAN.md
// §5.9). This is NOT a scroll rail on its own — wrap long item lists in a
// ListView/Flickable; NavGroup only renders header + body.
Column {
    id: root

    property string title: ""
    property bool open: true
    property bool hasActiveChild: false
    default property alias content: body.data

    signal toggled()

    width: parent ? parent.width : implicitWidth
    spacing: 2

    Item {
        id: header
        width: parent.width
        height: 26

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 4
            anchors.rightMargin: 2
            spacing: 6
            Rectangle { // accent tick marks the group holding the current item
                Layout.preferredWidth: 3
                Layout.preferredHeight: 12
                radius: 2
                color: root.hasActiveChild ? Theme.accent : "transparent"
            }
            Text {
                Layout.fillWidth: true
                text: root.title
                font.pixelSize: 10
                font.bold: true
                font.capitalization: Font.AllUppercase
                color: root.hasActiveChild ? Theme.accent : Theme.subtext
                elide: Text.ElideRight
            }
            Kirigami.Icon {
                width: 14
                height: 14
                source: root.open ? "arrow-down" : "arrow-up"
                fallback: "arrow-down"
                isMask: true
                color: Theme.subtext
            }
        }
        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: { root.open = !root.open; root.toggled() }
        }
    }

    Column {
        id: body
        width: parent.width
        visible: root.open
        spacing: 2
    }
}

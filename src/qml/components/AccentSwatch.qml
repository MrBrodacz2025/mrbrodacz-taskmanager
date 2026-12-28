import QtQuick
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// One selectable color chip for the accent / chart-color palettes.
Rectangle {
    id: root
    property color colorValue: "#FF7800"
    property string label: ""
    property bool selected: false
    property int chipSize: 34
    signal picked()

    implicitWidth: chipSize
    implicitHeight: chipSize
    radius: Math.round(chipSize * 0.32)
    color: colorValue
    border.width: 2
    border.color: selected ? Theme.text : Qt.alpha(colorValue, 0.5)
    scale: selected ? 1.08 : hovered ? 1.05 : 1.0
    Behavior on scale { NumberAnimation { duration: Theme.animMs; easing.type: Easing.OutCubic } }
    Behavior on border.color { ColorAnimation { duration: Theme.animMs } }

    readonly property bool hovered: mouse.containsMouse

    Kirigami.Icon {
        anchors.centerIn: parent
        width: Math.round(root.chipSize * 0.52)
        height: width
        visible: root.selected
        source: "dialog-ok-symbolic"
        fallback: "checks"
        isMask: true
        color: "#FFFFFF"
    }

    // contrast ring so light accents stay readable on a light card
    Rectangle {
        anchors.fill: parent
        anchors.margins: 2
        radius: parent.radius - 2
        color: "transparent"
        border.width: 1
        border.color: Qt.rgba(0, 0, 0, 0.22)
    }

    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.AllButtons
        cursorShape: Qt.PointingHandCursor
        onClicked: root.picked()
        Keys.onReturnPressed: root.picked()
        Keys.onSpacePressed: root.picked()
    }

    Accessible.role: Accessible.Button
    Accessible.name: root.label !== "" ? root.label : root.colorValue.toString()
    Accessible.checkable: true
    Accessible.checked: root.selected
    focus: true
}

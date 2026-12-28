import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// Accent-coloured switch used across the settings and autostart tables.
Rectangle {
    id: control
    property bool checked: false
    property real trackWidth: 46
    property real trackHeight: 25
    signal toggled(bool on)

    implicitWidth: trackWidth
    implicitHeight: trackHeight
    width: implicitWidth
    height: implicitHeight
    radius: height / 2
    opacity: enabled ? 1 : 0.4
    color: checked ? Theme.accent : (Theme.dark ? "#2B313B" : "#C9CFD8")
    border.width: 1
    border.color: checked ? Theme.accent : Theme.outline
    Behavior on color { ColorAnimation { duration: Theme.animMs } }
    Behavior on border.color { ColorAnimation { duration: Theme.animMs } }

    Rectangle {
        id: knob
        width: control.height - 7
        height: width
        radius: width / 2
        y: 3
        x: control.checked ? control.width - width - 3 : 3
        color: control.checked ? "#FFFFFF" : (Theme.dark ? "#8B94A2" : "#6B7280")
        Behavior on x { NumberAnimation { duration: Theme.animMs; easing.type: Easing.OutCubic } }
    }

    MouseArea {
        anchors.fill: parent
        enabled: control.enabled
        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: {
            control.checked = !control.checked
            control.toggled(control.checked)
        }
    }

    Accessible.role: Accessible.CheckBox
    Accessible.name: checked ? qsTr("on") : qsTr("off")
    Accessible.checkable: true
    Accessible.checked: checked
    activeFocusOnTab: true
    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Space || event.key === Qt.Key_Return) {
            event.accepted = true
            control.checked = !control.checked
            control.toggled(control.checked)
        }
    }
}

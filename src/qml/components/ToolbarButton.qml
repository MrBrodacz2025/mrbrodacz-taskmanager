import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Unified action button: outline variant by default, solid accent when primary.
Rectangle {
    id: control
    property string text: ""
    property string iconSource: ""
    property bool primary: false
    property bool destructive: false
    signal clicked()

    readonly property color accent: destructive ? Theme.danger : Theme.accent
    implicitHeight: 38
    implicitWidth: content.implicitWidth + 26
    width: implicitWidth
    height: implicitHeight
    radius: Theme.radiusSmall
    opacity: enabled ? 1 : 0.38
    color: primary ? accent : (ma.pressed ? Qt.alpha(accent, 0.18)
                             : (ma.containsMouse && enabled ? Theme.cardHover : "transparent"))
    border.width: 1
    border.color: primary ? accent : (ma.containsMouse && enabled ? accent : Theme.outline)
    Behavior on color { ColorAnimation { duration: Theme.animMs } }
    Behavior on border.color { ColorAnimation { duration: Theme.animMs } }
    Behavior on opacity { NumberAnimation { duration: Theme.animMs } }

    RowLayout {
        id: content
        anchors.centerIn: parent
        spacing: 8
        Kirigami.Icon {
            visible: String(control.iconSource).length > 0
            source: control.iconSource
            fallback: "list-symbolic"
            isMask: true
            color: control.primary ? "#FFFFFF" : (control.enabled ? control.accent : Theme.subtext)
            Layout.preferredWidth: 17
            Layout.preferredHeight: 17
        }
        Text {
            visible: control.text !== ""
            text: control.text
            font.pixelSize: 13
            font.bold: control.primary
            color: control.primary ? "#FFFFFF" : (control.enabled ? Theme.text : Theme.subtext)
        }
    }

    MouseArea {
        id: ma
        anchors.fill: parent
        enabled: control.enabled
        hoverEnabled: true
        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: control.clicked()
    }

    Accessible.role: Accessible.Button
    Accessible.name: control.text
    Accessible.onPressAction: if (control.enabled) control.clicked()
    activeFocusOnTab: true
    Keys.onReturnPressed: if (enabled) clicked()
    Keys.onSpacePressed: if (enabled) clicked()
}

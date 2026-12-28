import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Rounded search input with a leading icon and an optional clear button.
Rectangle {
    id: control
    property alias text: field.text
    property alias placeholder: field.placeholderText
    readonly property bool active: field.activeFocus

    implicitWidth: 260
    implicitHeight: 38
    radius: Theme.radiusSmall
    color: Theme.card
    border.width: 1
    border.color: active ? Theme.accent : Theme.outline
    Behavior on border.color { ColorAnimation { duration: Theme.animMs } }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 6
        spacing: 8

        Kirigami.Icon {
            source: "edit-find"
            fallback: "edit-find"
            isMask: true
            color: control.active ? Theme.accent : Theme.subtext
            Layout.preferredWidth: 17
            Layout.preferredHeight: 17
        }
        QQC.TextField {
            id: field
            Layout.fillWidth: true
            background: null
            echoMode: QQC.TextField.Normal
            font.pixelSize: 13
            color: Theme.text
            placeholderTextColor: Theme.subtext
            verticalAlignment: Text.AlignVCenter
        }
        QQC.ToolButton {
            visible: control.text.length > 0
            icon.name: "dialog-cancel"
            flat: true
            padding: 3
            icon.width: 15
            icon.height: 15
            onClicked: { field.text = ""; field.forceActiveFocus() }
            QQC.ToolTip.text: qsTr("Clear")
            QQC.ToolTip.visible: hovered
        }
    }
}

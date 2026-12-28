import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// One dialog shell for every confirmation and form in the app.
// Put fields in the default slot; handle confirm().
QQC.Dialog {
    id: root
    property string titleText: ""
    property string bodyText: ""
    property string iconSource: "dialog-question"
    property color tint: Theme.accent
    property string confirmLabel: qsTr("Confirm")
    property string cancelLabel: qsTr("Cancel")
    property bool destructive: false
    property int formWidth: 430
    property Item initialFocus: null
    signal confirm()
    default property alias form: bodySlot.data

    readonly property bool danger: destructive

    width: Math.min(formWidth, (parent ? parent.width : formWidth) - 60)
    x: (parent.width - width) / 2
    y: Math.max(24, (parent.height - height) / 3)
    modal: true
    dim: true
    closePolicy: QQC.Popup.CloseOnEscape | QQC.Popup.CloseOnPressOutside
    padding: 18

    onOpened: if (initialFocus) initialFocus.forceActiveFocus()

    background: Rectangle {
        radius: Theme.radius
        color: Theme.card
        border.width: 1
        border.color: Theme.outline
    }

    contentItem: ColumnLayout {
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Rectangle {
                Layout.preferredWidth: 34
                Layout.preferredHeight: 34
                radius: 17
                color: Qt.alpha(root.danger ? Theme.danger : root.tint, 0.16)
                Kirigami.Icon {
                    anchors.centerIn: parent
                    width: 19
                    height: 19
                    source: root.iconSource
                    fallback: "dialog-question"
                    isMask: true
                    color: root.danger ? Theme.danger : root.tint
                }
            }
            Text {
                text: root.titleText
                font.pixelSize: 15
                font.bold: true
                color: Theme.text
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
            }
        }
        Text {
            visible: root.bodyText !== ""
            text: root.bodyText
            font.pixelSize: 12
            color: Theme.subtext
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        ColumnLayout {
            id: bodySlot
            Layout.fillWidth: true
            spacing: 10
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            spacing: 10
            Item { Layout.fillWidth: true }
            ToolbarButton {
                text: root.cancelLabel
                iconSource: "dialog-cancel"
                onClicked: root.reject()
            }
            ToolbarButton {
                text: root.confirmLabel
                iconSource: root.danger ? "dialog-warning" : "dialog-ok-apply"
                destructive: root.danger
                primary: true
                onClicked: root.confirm()
            }
        }
    }
}

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Compact dropdown used by the toolbars: icon + current label + chevron.
// model is a list of { value, label } maps.
Rectangle {
    id: control
    property var model: []
    property string currentValue: ""
    property string iconSource: ""
    property string fallbackLabel: qsTr("All")
    signal picked(string value)

    readonly property string currentLabel: {
        for (const o of model)
            if (o.value === currentValue) return o.label
        return fallbackLabel
    }

    implicitWidth: 190
    implicitHeight: 38
    radius: Theme.radiusSmall
    color: Theme.card
    border.width: 1
    border.color: popup.visible ? Theme.accent : (ma.containsMouse ? Theme.accent : Theme.outline)
    Behavior on border.color { ColorAnimation { duration: Theme.animMs } }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 11
        anchors.rightMargin: 9
        spacing: 8
        Kirigami.Icon {
            visible: String(control.iconSource).length > 0
            source: control.iconSource
            fallback: "view-filter"
            isMask: true
            color: Theme.subtext
            Layout.preferredWidth: 16
            Layout.preferredHeight: 16
        }
        Text {
            text: control.currentLabel
            font.pixelSize: 13
            color: Theme.text
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        Kirigami.Icon {
            source: popup.visible ? "arrow-up" : "arrow-down"
            fallback: "arrow-down"
            isMask: true
            color: Theme.subtext
            Layout.preferredWidth: 15
            Layout.preferredHeight: 15
        }
    }

    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: popup.visible ? popup.close() : popup.open()
    }

    Accessible.role: Accessible.ComboBox
    Accessible.name: control.currentLabel
    activeFocusOnTab: true
    Keys.onReturnPressed: popup.open()
    Keys.onSpacePressed: popup.open()

    QQC.Popup {
        id: popup
        parent: control.parent ? control.parent : control
        y: control.height + 4
        width: Math.max(control.width, 170)
        implicitHeight: Math.min(optionList.contentHeight + 12, 340)
        margins: 4
        closePolicy: QQC.Popup.CloseOnPressOutside | QQC.Popup.CloseOnEscape

        background: Rectangle {
            radius: Theme.radiusSmall
            color: Theme.card
            border.width: 1
            border.color: Theme.outline
        }

        contentItem: ListView {
            id: optionList
            model: control.model
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            QQC.ScrollBar.vertical: QQC.ScrollBar {}
            spacing: 2

            delegate: Rectangle {
                required property var modelData
                required property int index
                width: optionList.width
                height: 34
                radius: 8
                color: rowArea.containsMouse ? Theme.cardHover : "transparent"
                Behavior on color { ColorAnimation { duration: 100 } }
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 11
                    anchors.rightMargin: 8
                    spacing: 8
                    Text {
                        text: modelData.label
                        font.pixelSize: 13
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        color: modelData.value === control.currentValue ? Theme.accent : Theme.text
                        font.bold: modelData.value === control.currentValue
                    }
                    Kirigami.Icon {
                        visible: modelData.value === control.currentValue
                        source: "object-select-symbolic"
                        fallback: "object-select"
                        isMask: true
                        color: Theme.accent
                        Layout.preferredWidth: 15
                        Layout.preferredHeight: 15
                    }
                }
                MouseArea {
                    id: rowArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        popup.close()
                        control.picked(modelData.value)
                    }
                }
            }
        }
    }
}

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Numeric stepper shown as a compact field with stacked arrows (settings rows).
Rectangle {
    id: control
    property int value: 0
    property int from: 0
    property int to: 100
    property int step: 1
    property string suffix: ""
    property int decimals: 0
    signal committed(int value)

    implicitWidth: 118
    implicitHeight: 36
    radius: Theme.radiusSmall
    opacity: enabled ? 1 : 0.4
    color: Theme.card
    border.width: 1
    border.color: activeFocus ? Theme.accent : Theme.outline
    Behavior on border.color { ColorAnimation { duration: Theme.animMs } }

    function bump(dir) {
        if (!enabled) return
        const next = Math.min(to, Math.max(from, value + dir * step))
        if (next === value) return
        value = next
        committed(value)
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 11
        anchors.rightMargin: 4
        spacing: 6

        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignRight
            font: Qt.font({ family: "monospace", pixelSize: 13, weight: Font.Medium })
            color: Theme.text
            text: (control.decimals > 0 ? value.toFixed(control.decimals) : String(value))
                  + (control.suffix === "%" ? " %" : control.suffix)
        }
        ColumnLayout {
            spacing: 0
            // The delegates anchor their icons instead of contributing an implicit
            // width, so the column would collapse to 0 and the arrows would land on
            // top of the value.
            Layout.preferredWidth: 16
            Layout.minimumWidth: 16
            Layout.fillHeight: true
            Layout.preferredHeight: control.implicitHeight - 8
            Repeater {
                model: [1, -1]
                delegate: Item {
                    required property int modelData
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Kirigami.Icon {
                        anchors.centerIn: parent
                        source: modelData > 0 ? "arrow-up" : "arrow-down"
                        fallback: modelData > 0 ? "arrow-up" : "arrow-down"
                        isMask: true
                        width: 14
                        height: 14
                        color: upArea.containsMouse ? Theme.accent : Theme.subtext
                    }
                    MouseArea {
                        id: upArea
                        anchors.fill: parent
                        hoverEnabled: true
                        enabled: control.enabled
                        cursorShape: Qt.PointingHandCursor
                        onClicked: control.bump(modelData)
                    }
                }
            }
        }
    }

    Accessible.role: Accessible.SpinBox
    Accessible.name: String(value)
    activeFocusOnTab: true
    Keys.onUpPressed: bump(1)
    Keys.onDownPressed: bump(-1)
}

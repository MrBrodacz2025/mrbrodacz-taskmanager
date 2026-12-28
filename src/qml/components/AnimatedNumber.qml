import QtQuick
import org.mrbrodacz.taskmanager

// Number that tweens smoothly whenever the bound value changes (live counters).
Text {
    id: root
    property real value: 0
    property int precision: 0
    property string suffix: ""
    color: Theme.text
    font: Qt.font({ pixelSize: 26, weight: Font.DemiBold })

    Behavior on value { NumberAnimation { duration: 280; easing.type: Easing.OutCubic } }
    text: value < 0 ? "—" : App.fmtNum(value, precision) + suffix
}

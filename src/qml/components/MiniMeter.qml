import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager // Theme, LineChartItem

// Compact meter row used in the sidebar footer.
RowLayout {
    id: root
    property string label: ""
    property real value: 0        // 0..100 (negative = unavailable)
    property var history: []

    spacing: 8
    Text {
        text: root.label
        font.pixelSize: 11
        font.bold: true
        color: Theme.subtext
        Layout.preferredWidth: 34
    }
    LineChartItem {
        Layout.fillWidth: true
        Layout.preferredHeight: 20
        series: root.history
        lineColor: Theme.usageColor(root.value)
        areaColor: Qt.alpha(Theme.usageColor(root.value), 0.25)
        showFill: true
        showGrid: false
        lineWidth: 1.5
        maxValue: 100
    }
    Text {
        text: root.value < 0 ? "—" : Math.round(root.value) + "%"
        font: Qt.font({ family: "monospace", pixelSize: 11 })
        color: Theme.text
        Layout.preferredWidth: 36
        horizontalAlignment: Text.AlignRight
    }
}

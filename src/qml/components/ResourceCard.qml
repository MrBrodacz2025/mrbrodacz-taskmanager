import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Large dashboard monitoring card: header, value, chart, footer rows. Clickable.
Rectangle {
    id: card
    property string title: ""
    property string iconSource: ""
    property string valueText: ""
    property string subText: ""
    property string topRight: ""
    property color tint: Theme.accent
    property var rows: []              // [{label, value}] footer lines
    property alias series: chart.series
    property alias series2: chart.series2
    property alias axisUnit: chart.axisUnit
    property alias axisBytes: chart.axisBytes
    property alias windowSeconds: chart.windowSeconds
    property alias chartMax: chart.maxValue
    property alias chart: chart
    default property alias content: extra.data
    signal clicked()

    radius: Theme.radius
    color: hoverGlow.opacity > 0.5 ? Theme.cardHover : Theme.card
    border.width: 1
    border.color: ma.containsMouse ? Qt.alpha(tint, 0.55) : Theme.outline
    Behavior on border.color { ColorAnimation { duration: Theme.animMs } }
    Behavior on color { ColorAnimation { duration: Theme.animMs } }
    scale: ma.pressed ? 0.985 : 1.0
    Behavior on scale { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }

    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: card.clicked()
        onEntered: hoverGlow.opacity = 1
        onExited: hoverGlow.opacity = 0
    }
    Rectangle {
        id: hoverGlow
        anchors.fill: parent
        radius: Theme.radius
        color: Theme.cardHover
        opacity: 0
        Behavior on opacity { NumberAnimation { duration: Theme.animMs } }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 15
        spacing: 5
        RowLayout {
            spacing: 10
            Layout.fillWidth: true
            Rectangle {
                Layout.preferredWidth: 34
                Layout.preferredHeight: 34
                radius: 10
                color: Qt.alpha(card.tint, 0.14)
                Kirigami.Icon {
                    anchors.centerIn: parent
                    width: 20
                    height: 20
                    source: card.iconSource
                    isMask: true
                    color: card.tint
                }
            }
            ColumnLayout {
                spacing: 1
                Layout.fillWidth: true
                Text { text: card.title; font.pixelSize: 15; font.bold: true; color: Theme.text; elide: Text.ElideRight; Layout.fillWidth: true }
                Text { visible: card.subText !== ""; text: card.subText; font.pixelSize: 11; color: Theme.subtext; elide: Text.ElideRight; Layout.fillWidth: true }
            }
            Text { visible: card.topRight !== ""; text: card.topRight; font.pixelSize: 11; color: Theme.subtext }
        }
        Text {
            visible: card.valueText !== ""
            text: card.valueText
            font: Qt.font({ pixelSize: 21, weight: Font.DemiBold })
            color: card.tint
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        ColumnLayout { id: extra; Layout.fillWidth: true; spacing: 4 }
        LineChartItem {
            id: chart
            Layout.fillWidth: true
            Layout.preferredHeight: 84
            lineColor: card.tint
            areaColor: Qt.alpha(card.tint, 0.22)
            lineColor2: Qt.alpha(card.tint, 0.55)
            areaColor2: Qt.alpha(card.tint, 0.10)
            showGrid: true
            lineWidth: 1.8
        }
        Repeater {
            model: card.rows
            delegate: RowLayout {
                required property var modelData
                Layout.fillWidth: true
                spacing: 8
                Text { text: modelData.label; font.pixelSize: 11; color: Theme.subtext; elide: Text.ElideRight }
                Item { Layout.fillWidth: true }
                Text { text: modelData.value; font.pixelSize: 11; color: Theme.text; elide: Text.ElideRight }
            }
        }
    }
}

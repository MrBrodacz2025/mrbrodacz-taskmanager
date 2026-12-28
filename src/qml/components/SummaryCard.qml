import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Compact top-row card: icon + title, big tinted value, sparkline or progress bar.
Rectangle {
    id: card
    property string title: ""
    property string iconSource: ""
    property string valueText: ""
    property string subText: ""
    property color tint: Theme.accent
    property real progress: -1          // 0..100 bar instead of sparkline (<0 = none)
    property real chartMax: 0
    property alias series: chart.series
    property alias series2: chart.series2
    signal clicked()

    radius: Theme.radius
    color: Theme.card
    border.width: 1
    border.color: ma.containsMouse ? Qt.alpha(tint, 0.55) : Theme.outline
    Behavior on border.color { ColorAnimation { duration: Theme.animMs } }
    implicitHeight: col.implicitHeight + 28

    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: card.clicked()
    }

    ColumnLayout {
        id: col
        anchors.fill: parent
        anchors.margins: 14
        spacing: 4
        RowLayout {
            spacing: 8
            Layout.fillWidth: true
            Kirigami.Icon {
                source: card.iconSource
                visible: String(source).length > 0
                Layout.preferredWidth: 20
                Layout.preferredHeight: 20
                isMask: true
                color: card.tint
            }
            Text {
                text: card.title
                font.pixelSize: 13
                font.bold: true
                color: Theme.text
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
        }
        Text {
            text: card.valueText
            font: Qt.font({ pixelSize: 24, weight: Font.DemiBold })
            color: card.tint
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        Text {
            visible: card.subText !== ""
            text: card.subText
            font.pixelSize: 11
            color: Theme.subtext
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        Item { Layout.fillHeight: true; Layout.minimumHeight: 4 }
        Rectangle { // progress bar variant
            visible: card.progress >= 0
            Layout.fillWidth: true
            Layout.preferredHeight: 5
            Layout.bottomMargin: 2
            radius: 3
            color: Theme.cardHover
            Rectangle {
                anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
                width: parent.width * Math.min(Math.max(card.progress, 0), 100) / 100
                radius: 3
                color: card.tint
                Behavior on width { NumberAnimation { duration: 400; easing.type: Easing.OutCubic } }
            }
        }
        LineChartItem { // sparkline variant
            id: chart
            visible: card.progress < 0 && series.length >= 2
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            lineColor: card.tint
            areaColor: Qt.alpha(card.tint, 0.25)
            lineColor2: Qt.alpha(card.tint, 0.55)
            areaColor2: Qt.alpha(card.tint, 0.12)
            showGrid: false
            lineWidth: 1.6
            maxValue: card.chartMax
        }
    }
}

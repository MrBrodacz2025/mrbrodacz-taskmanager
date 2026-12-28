import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Rounded card container: title row, big value, subtext, free content area.
Rectangle {
    id: card
    property alias title: titleText.text
    property alias iconSource: cardIcon.source
    property string valueText: ""
    property string subText: ""
    property color valueColor: Theme.text
    property alias contentData: contentCol.data
    property alias contentSpacing: contentCol.spacing

    radius: Theme.radius
    color: Theme.card
    border.width: 1
    border.color: Theme.outline
    implicitHeight: col.implicitHeight + 32

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.NoButton
        onEntered: hoverRect.opacity = 1
        onExited: hoverRect.opacity = 0
    }
    Rectangle {
        id: hoverRect
        anchors.fill: parent
        radius: Theme.radius
        color: Theme.cardHover
        opacity: 0
        Behavior on opacity { NumberAnimation { duration: 160 } }
    }

    ColumnLayout {
        id: col
        anchors.fill: parent
        anchors.margins: 16
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Kirigami.Icon {
                id: cardIcon
                visible: String(source).length > 0
                Layout.preferredWidth: 18
                Layout.preferredHeight: 18
                isMask: true
                color: Theme.accent
            }
            Text {
                id: titleText
                font.pixelSize: 12
                font.bold: true
                color: Theme.subtext
                Layout.fillWidth: true
                elide: Text.ElideRight
            }
        }

        Text {
            visible: card.valueText !== ""
            text: card.valueText
            font: Qt.font({ pixelSize: 26, weight: Font.DemiBold })
            color: card.valueColor
        }
        Text {
            visible: card.subText !== ""
            text: card.subText
            font.pixelSize: 12
            color: Theme.subtext
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        ColumnLayout {
            id: contentCol
            Layout.fillWidth: true
            spacing: 6
        }
    }
}

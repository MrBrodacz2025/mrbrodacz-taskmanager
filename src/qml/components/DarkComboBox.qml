import QtQuick
import QtQuick.Controls as QQC
import org.mrbrodacz.taskmanager

// ComboBox with the design-system look (card fill, 10 px radius, accent focus,
// dark popup). The platform style cannot be relied on: it follows the system
// color scheme and renders light inside the app's own dark theme.
QQC.ComboBox {
    id: control

    implicitHeight: 32
    implicitContentWidthPolicy: QQC.ComboBox.WidestText
    padding: 10
    spacing: 6

    contentItem: Text {
        leftPadding: 2
        text: control.displayText
        font: control.font
        color: Theme.text
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: Text {
        x: control.width - control.padding - width - 2
        anchors.verticalCenter: parent.verticalCenter
        text: "▾"
        font.pixelSize: 13
        color: Theme.subtext
    }

    background: Rectangle {
        radius: Theme.radiusSmall
        color: control.hovered ? Theme.cardHover : Theme.card
        border.width: control.activeFocus ? 1 : 1
        border.color: control.activeFocus ? Qt.alpha(Theme.accent, 0.7) : Theme.outline
        Behavior on border.color { ColorAnimation { duration: Theme.animMs } }
        Behavior on color { ColorAnimation { duration: Theme.animMs } }
    }

    popup: QQC.Popup {
        y: control.height + 4
        width: control.width
        implicitHeight: Math.min(contentItem.implicitHeight + 8, 320)
        padding: 4
        margins: 0

        background: Rectangle {
            radius: Theme.radiusSmall
            color: Theme.panel
            border.width: 1
            border.color: Theme.outline
        }

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            QQC.ScrollIndicator.vertical: QQC.ScrollIndicator { }
        }
    }

    delegate: QQC.ItemDelegate {
        width: control.width - 8
        height: 30
        padding: 6
        text: modelData ?? model[control.textRole] ?? ""
        font: control.font
        contentItem: Text {
            text: parent.text
            font: parent.font
            color: highlighted ? Theme.text : Theme.subtext
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: 8
            color: highlighted ? Qt.alpha(Theme.accent, 0.22)
                   : control.highlightedIndex === index ? Theme.cardHover : "transparent"
        }
        highlighted: control.highlightedIndex === index
    }
}

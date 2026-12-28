import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Single game-tool integration status badge (mockup 01 "Gry i multimedia" row).
// Three states:
//   0 = absent   (not installed / not detected) — Theme.subtext dot
//   1 = installed/detected — Theme.accent dot
//   2 = running  — Theme.success dot + pulse
Rectangle {
    id: root
    property string toolName: ""
    property string iconSource: "application-games"
    property int state: 0
    property string detail: ""      // e.g. "9 games" or "v3 Proton runtimes"
    property string tooltip: ""

    readonly property color dotTint: state >= 2 ? Theme.success
                                      : state === 1 ? Theme.accent : Theme.subtext

    radius: height / 2
    height: inner.implicitHeight + 12
    implicitWidth: inner.implicitWidth + 20
    color: Theme.card
    border.width: 1
    border.color: Theme.outline

    RowLayout {
        id: inner
        anchors.centerIn: parent
        spacing: 7

        Kirigami.Icon {
            Layout.preferredWidth: 15; Layout.preferredHeight: 15
            source: root.iconSource; fallback: "application-games"
            isMask: true; color: root.dotTint
        }
        // Status dot
        Rectangle {
            Layout.preferredWidth: 7; Layout.preferredHeight: 7
            radius: 4
            color: root.dotTint
            SequentialAnimation on scale {
                running: root.state >= 2
                loops: Animation.Infinite
                NumberAnimation { from: 1; to: 1.4; duration: 700; easing.type: Easing.InOutQuad }
                NumberAnimation { from: 1.4; to: 1; duration: 700; easing.type: Easing.InOutQuad }
            }
        }
        Text {
            text: root.toolName
            font.pixelSize: 12; font.bold: true; color: Theme.text
        }
        Text {
            visible: root.detail.length > 0
            text: root.detail
            font.pixelSize: 11; color: Theme.subtext
        }
    }

    // Hover tooltip — Kirigami 6 no longer ships WhatsThisTooltip, so use the
    // same QQC.ToolTip pattern the Sidebar uses.
    MouseArea {
        id: badgeMouse
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.NoButton
        QQC.ToolTip {
            text: root.tooltip
            visible: badgeMouse.containsMouse && root.tooltip.length > 0
            delay: 400
        }
    }
}

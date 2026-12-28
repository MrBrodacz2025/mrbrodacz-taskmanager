import QtQuick
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Transient status bar shared by every page (replaces the per-page inline toasts).
Rectangle {
    id: root
    property string message: ""
    property bool error: false
    property string iconSource: ""
    property int displayMs: 4500

    width: Math.min(label.implicitWidth + 56, parent ? parent.width - 40 : 520)
    height: 38
    radius: Theme.radiusSmall
    color: Theme.card
    border.width: 1
    border.color: error ? Theme.danger : Theme.accent
    opacity: 0
    z: 200
    Behavior on opacity { NumberAnimation { duration: 220 } }

    Row {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 9
        Kirigami.Icon {
            id: icon
            visible: String(root.iconSource).length > 0
            source: root.iconSource
            fallback: "dialog-information"
            isMask: true
            color: root.error ? Theme.danger : Theme.accent
            width: 17
            height: 17
            anchors.verticalCenter: parent.verticalCenter
        }
        Text {
            id: label
            width: parent.width - icon.width - parent.spacing
            text: root.message
            font.pixelSize: 12
            color: root.error ? Theme.danger : Theme.text
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    Timer {
        id: timer
        interval: root.displayMs
        onTriggered: root.opacity = 0
    }

    function show(msg, isError, icon) {
        if (msg === undefined || msg === null || String(msg).length === 0) return
        root.message = String(msg)
        root.error = !!isError
        root.iconSource = icon || (root.error ? "dialog-error" : "dialog-ok-apply")
        root.opacity = 1
        timer.restart()
    }
}

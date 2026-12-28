import QtQuick
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Circular app-icon badge used in the autostart table and details header.
Rectangle {
    id: root
    property string source: ""
    property string fallbackIcon: "application-x-executable"
    property color tint: Theme.text
    property int size: 34

    readonly property bool bitmap: String(root.source).startsWith("file:")
                                   || String(root.source).startsWith("/")

    implicitWidth: size
    implicitHeight: size
    width: implicitWidth
    height: implicitHeight
    radius: size / 2
    color: Theme.dark ? "#1F242D" : "#E4E7EC"
    border.width: 1
    border.color: Theme.outline

    Kirigami.Icon {
        anchors.centerIn: parent
        width: parent.width * 0.6
        height: parent.height * 0.6
        source: root.source || root.fallbackIcon
        fallback: root.fallbackIcon
        isMask: !root.bitmap
        color: root.tint
    }
}

import QtQuick
import org.mrbrodacz.taskmanager

// Horizontal usage bar (0..100), auto-colored by threshold, animated.
Rectangle {
    id: meter
    property real value: 0          // values <0 render as "no data"
    property color overrideColor: "transparent"
    property bool autoColor: true

    height: 8
    radius: height / 2
    color: Qt.alpha(Theme.subtext, 0.18)

    Rectangle {
        width: parent.width * Math.min(Math.max(meter.value, 0), 100) / 100
        height: parent.height
        radius: parent.radius
        color: meter.overrideColor !== "transparent" ? meter.overrideColor
             : meter.autoColor ? Theme.usageColor(meter.value) : Theme.accent
        Behavior on width { NumberAnimation { duration: 400; easing.type: Easing.OutCubic } }
    }
}

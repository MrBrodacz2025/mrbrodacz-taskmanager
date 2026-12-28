import QtQuick
import org.mrbrodacz.taskmanager

// Miniature of the app chrome used as the theme chooser preview.
// mode: "dark" | "light" | "system"
Rectangle {
    id: root
    property string mode: "dark"
    property color accent: Theme.accent
    property bool selected: false
    property int thumbHeight: 86
    signal picked()

    readonly property bool darkPreview: mode !== "light"
    readonly property color chromeBg: darkPreview ? "#181C23" : "#FFFFFF"
    readonly property color chromeLine: darkPreview ? "#2A303A" : "#D7DBE2"

    implicitWidth: 128
    implicitHeight: thumbHeight
    radius: Theme.radiusSmall
    color: mode === "system" ? (Theme.dark ? "#12161C" : "#EDEEF1")
                              : darkPreview ? "#0B0D10" : "#F1F2F4"
    border.width: selected ? 2 : 1
    border.color: selected ? accent : Theme.outline
    Behavior on border.color { ColorAnimation { duration: Theme.animMs } }

    // sidebar
    Rectangle {
        id: frame
        anchors.fill: parent
        anchors.margins: root.selected ? 2 : 1
        radius: Math.max(0, root.radius - anchors.margins)
        color: root.darkPreview ? "#0F1217" : "#F5F6F8"

        Rectangle {
            id: sideBar
            anchors { left: parent.left; top: parent.top; bottom: parent.bottom }
            anchors.margins: 1
            width: Math.round(parent.width * 0.26) - 1
            radius: 4
            color: root.chromeBg

            Column {
                id: sideItems
                anchors { left: parent.left; right: parent.right; top: parent.top }
                anchors.margins: 5
                spacing: 4
                Repeater {
                    model: 4
                    delegate: Rectangle {
                        required property int index
                        width: sideItems.width
                        height: 4
                        radius: 2
                        color: index === 1 ? root.accent : root.chromeLine
                    }
                }
            }
        }

        // header line
        Rectangle {
            anchors { left: sideBar.right; right: parent.right; top: parent.top }
            anchors.leftMargin: 7
            anchors.rightMargin: 7
            anchors.topMargin: 7
            height: 6
            radius: 3
            color: root.chromeLine
        }

        // summary cards
        Row {
            id: cards
            anchors { left: sideBar.right; right: parent.right; top: parent.top }
            anchors.leftMargin: 7
            anchors.rightMargin: 7
            anchors.topMargin: 19
            height: Math.round(parent.height * 0.26)
            spacing: 5

            Repeater {
                model: 3
                delegate: Rectangle {
                    required property int index
                    width: (cards.width - cards.spacing * 2) / 3
                    height: cards.height
                    radius: 4
                    color: root.chromeBg
                    border.width: 1
                    border.color: root.darkPreview ? "#292E38" : "#E2E5EA"
                    Rectangle {
                        anchors { left: parent.left; bottom: parent.bottom }
                        anchors.margins: 3
                        width: 7
                        height: 7
                        radius: 4
                        color: index === 0 ? root.accent
                             : index === 1 ? (root.darkPreview ? "#2ECC71" : "#1E8449")
                                           : (root.darkPreview ? "#9298A3" : "#9AA1AC")
                    }
                }
            }
        }

        // chart area
        Rectangle {
            id: chartBox
            anchors { left: sideBar.right; right: parent.right; top: cards.bottom; bottom: parent.bottom }
            anchors.leftMargin: 7
            anchors.rightMargin: 7
            anchors.topMargin: 5
            anchors.bottomMargin: 7
            radius: 4
            color: root.chromeBg
            border.width: 1
            border.color: root.darkPreview ? "#292E38" : "#E2E5EA"

            Canvas {
                id: wave
                anchors.fill: parent
                anchors.margins: 3
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    const pts = [0.55, 0.62, 0.30, 0.44, 0.22, 0.38, 0.16]
                    ctx.beginPath()
                    ctx.moveTo(0, height * 0.72)
                    for (let i = 0; i < pts.length; ++i)
                        ctx.lineTo(width * ((i + 1) / (pts.length + 1)), height * pts[i])
                    ctx.strokeStyle = Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.95)
                    ctx.lineWidth = Math.max(1.4, height * 0.07)
                    ctx.lineJoin = "round"
                    ctx.stroke()
                }
            }
        }
    }

    onAccentChanged: wave.requestPaint()
    onModeChanged: wave.requestPaint()

    // split badge marking the "follow system" choice
    Rectangle {
        visible: root.mode === "system"
        anchors { top: parent.top; right: parent.right }
        anchors.margins: 5
        width: 16
        height: 16
        radius: 8
        border.width: 1
        border.color: Theme.outline
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "#0B0D10" }
            GradientStop { position: 1.0; color: "#F1F2F4" }
        }
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.picked()
        Keys.onReturnPressed: root.picked()
        Keys.onSpacePressed: root.picked()
    }
    Accessible.role: Accessible.RadioButton
    Accessible.name: mode
    Accessible.checked: selected
    focus: true
}

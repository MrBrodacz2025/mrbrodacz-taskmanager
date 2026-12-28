import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Running-game card (mockup 01, docs/EXPANSION_PLAN.md §4 rows 1–5).
// Binds every field to the GameMonitor QVariantMap; absent values fall back to
// the exact §4 EN strings rather than a placeholder number.
Rectangle {
    id: root
    property var game: ({})
    signal clicked()

    readonly property int pid:        Number(game.pid ?? -1)
    readonly property string name: {
        const n = String(game.name ?? "")
        if (n.length > 0) return n
        const exe = String(game.exe ?? "")
        return exe.length > 0 ? exe.split("/").pop() : qsTr("Game %1").arg(pid)
    }
    readonly property string engine:   String(game.engine ?? "Native")
    readonly property bool   mangohud: game.mangohud === true
    readonly property bool   hasFps:   game.fps          !== undefined && Number(game.fps)          >= 0
    readonly property bool   hasFt:    game.frametimeMs  !== undefined && Number(game.frametimeMs)  >= 0
    readonly property bool   hasVram:  game.vramUsedMb   !== undefined && Number(game.vramUsedMb)   >= 0
    readonly property bool   hasGpu:   game.gpuUtil      !== undefined && Number(game.gpuUtil)       >= 0

    radius: Theme.radius
    color: Theme.card
    border.width: 1
    border.color: Theme.outline
    implicitHeight: cardCol.implicitHeight + 28
    implicitWidth: 400

    ColumnLayout {
        id: cardCol
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 14 }
        spacing: 8

        // ---- header row -----------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Kirigami.Icon {
                Layout.preferredWidth: 18; Layout.preferredHeight: 18
                source: "input-gaming"; fallback: "application-games"
                isMask: true; color: Theme.accent
            }
            Text {
                text: root.name
                font.pixelSize: 13; font.bold: true; color: Theme.text
                Layout.fillWidth: true; elide: Text.ElideRight
            }
            Badge { text: root.engine; tint: Theme.accent }
            Badge { visible: root.mangohud; text: "MangoHud"; tint: Theme.success }
            Text {
                text: "PID " + root.pid
                font.family: "monospace"; font.pixelSize: 11; color: Theme.subtext
            }
        }

        // ---- stats row ------------------------------------------------------
        // Each stat cell is a mini column: label, value (or §4 fallback), hint.
        GridLayout {
            Layout.fillWidth: true
            columns: 4
            rowSpacing: 6; columnSpacing: 14

            // FPS (§4 row 1)
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Text { text: qsTr("FPS"); font.pixelSize: 11; color: Theme.subtext }
                Text {
                    text: root.hasFps
                        ? Math.round(Number(game.fps)) + " fps"
                        : qsTr("No FPS source")
                    font.family: "monospace"; font.pixelSize: 14
                    font.bold: root.hasFps
                    color: root.hasFps ? Theme.success : Theme.subtext
                }
                // §4 row 2 hint
                Text {
                    visible: !root.hasFps
                    text: qsTr("FPS appears when a game runs with the MangoHud overlay")
                    font.pixelSize: 10; color: Theme.subtext; opacity: 0.75
                    wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
            }

            // Frametime (§4 row 3)
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Text { text: qsTr("Frame time"); font.pixelSize: 11; color: Theme.subtext }
                Text {
                    text: root.hasFt
                        ? App.fmtNum(Number(game.frametimeMs), 1) + " ms"
                        : qsTr("No frametime source")
                    font.family: "monospace"; font.pixelSize: 14
                    font.bold: root.hasFt
                    color: root.hasFt ? Theme.text : Theme.subtext
                }
                // §4 row 4 hint
                Text {
                    visible: !root.hasFt
                    text: qsTr("Enable MangoHud logging to collect frametimes")
                    font.pixelSize: 10; color: Theme.subtext; opacity: 0.75
                    wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
            }

            // VRAM
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Text { text: qsTr("VRAM"); font.pixelSize: 11; color: Theme.subtext }
                Text {
                    text: root.hasVram
                        ? Math.round(Number(game.vramUsedMb)) + " / "
                          + Math.round(Number(game.vramTotalMb)) + " MiB"
                        : qsTr("No VRAM source")
                    font.family: "monospace"; font.pixelSize: 14; color: root.hasVram ? Theme.text : Theme.subtext
                }
            }

            // GPU utilisation
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1
                Text { text: qsTr("GPU util"); font.pixelSize: 11; color: Theme.subtext }
                Text {
                    text: root.hasGpu
                        ? Math.round(Number(game.gpuUtil)) + " %"
                        : qsTr("No GPU source")
                    font.family: "monospace"; font.pixelSize: 14; color: root.hasGpu ? Theme.text : Theme.subtext
                }
            }
        }
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// logind users + sessions. Data comes pre-aggregated from
// Monitor.users (process CPU/RAM summed per uid on the sampler thread).
Item {
    id: root

    property var userList: Monitor.users.users
    // self first, then busiest by RSS
    property var sorted: {
        const l = (userList || []).slice()
        l.sort((a, b) => {
            if (a.self !== b.self) return a.self ? -1 : 1
            return Number(b.rss ?? 0) - Number(a.rss ?? 0)
        })
        return l
    }
    property int expandedUid: -1

    function stateColor(s) {
        if (s === "active") return Theme.success
        if (s === "online") return Theme.accent
        if (s === "closing") return Theme.warning
        return Theme.subtext
    }
    function classColor(c) {
        if (c === "greeter" || c === "lock-screen") return Theme.warning
        if (c === "manager") return Theme.subtext
        return Theme.accent
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.pageMargin
        anchors.rightMargin: Theme.pageMargin
        anchors.topMargin: Theme.pageMargin
        anchors.bottomMargin: 12
        spacing: 12

        PageHeader {
            title: qsTr("Users")
            subtitle: qsTr("logind sessions · seat %1").arg(
                Monitor.users.currentSeat.length > 0 ? Monitor.users.currentSeat : qsTr("unknown"))
            actionsData: [refreshButton]
        }
        QQC.ToolButton {
            id: refreshButton
            icon.name: "view-refresh"
            flat: true
            // users refresh with the sampler; this only nudges the UI
            onClicked: root.userList = Monitor.users.users
            QQC.ToolTip.text: qsTr("Show latest snapshot")
            QQC.ToolTip.visible: hovered
        }

        RowLayout {
            spacing: 10
            Repeater {
                model: [
                    { label: qsTr("Logged users"), value: String(root.sorted.length) },
                    { label: qsTr("Sessions"), value: String(root.sorted.reduce(
                        (n, u) => n + ((u.sessions || []).length), 0)) },
                    { label: qsTr("Active seat"),
                      value: Monitor.users.currentSeat.length > 0 ? Monitor.users.currentSeat : "—" }
                ]
                delegate: StatCard {
                    required property var modelData
                    Layout.preferredWidth: 200
                    Layout.maximumWidth: 240
                    Layout.fillWidth: true
                    title: modelData.label
                    valueText: modelData.value
                }
            }
            Item { Layout.fillWidth: true }
        }

        Flickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: col.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            QQC.ScrollBar.vertical: QQC.ScrollBar {}

            ColumnLayout {
                id: col
                width: parent.width
                spacing: 10
                Repeater {
                    model: root.sorted
                    delegate: userCardComp
                }
            }
        }

        Text {
            visible: root.sorted.length === 0
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("No logind users are reachable on the system bus.")
            color: Theme.subtext
            font.pixelSize: 12
        }
    }

    Component {
        id: userCardComp
        Rectangle {
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: cardCol.implicitHeight + 28
            radius: Theme.radius
            color: Theme.card
            border.color: Qt.alpha(Theme.accent, modelData.self ? 0.45 : 0.0)
            border.width: 1
            property bool expanded: root.expandedUid === Number(modelData.uid)

            ColumnLayout {
                id: cardCol
                anchors.fill: parent
                anchors.margins: 14
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    // avatar disc
                    Rectangle {
                        Layout.preferredWidth: 42
                        Layout.preferredHeight: 42
                        radius: 21
                        color: Qt.alpha(Theme.accent, modelData.self ? 0.25 : 0.12)
                        Text {
                            anchors.centerIn: parent
                            text: String(modelData.name ?? "?").substring(0, 2).toUpperCase()
                            color: Theme.accent
                            font.pixelSize: 16
                            font.weight: Font.DemiBold
                        }
                    }
                    ColumnLayout {
                        spacing: 2
                        Layout.fillWidth: true
                        RowLayout {
                            spacing: 8
                            Text {
                                text: String(modelData.name)
                                color: Theme.text
                                font.pixelSize: 15
                                font.weight: Font.DemiBold
                            }
                            Badge {
                                visible: modelData.self === true
                                text: qsTr("you")
                                tint: Theme.accent
                            }
                        }
                        Text {
                            text: qsTr("UID %1").arg(modelData.uid)
                            color: Theme.subtext
                            font.pixelSize: 11
                        }
                    }
                    Badge { text: String(modelData.state ?? "—"); tint: root.stateColor(String(modelData.state)) }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 18
                    MiniMeter {
                        label: qsTr("CPU")
                        value: Math.min(100, Number(modelData.cpu ?? 0))
                        Layout.fillWidth: true
                    }
                    ColumnLayout {
                        spacing: 0
                        Text {
                            text: App.fmtBytes(Number(modelData.rss ?? 0))
                            color: Theme.text
                            font.pixelSize: 13
                            font.weight: Font.Medium
                        }
                        Text { text: qsTr("memory"); color: Theme.subtext; font.pixelSize: 10 }
                    }
                    ColumnLayout {
                        spacing: 0
                        Text {
                            text: String(modelData.processCount ?? 0)
                            color: Theme.text
                            font.pixelSize: 13
                            font.weight: Font.Medium
                        }
                        Text { text: qsTr("processes"); color: Theme.subtext; font.pixelSize: 10 }
                    }
                    ColumnLayout {
                        spacing: 0
                        Text {
                            text: String((modelData.sessions || []).length)
                            color: Theme.text
                            font.pixelSize: 13
                            font.weight: Font.Medium
                        }
                        Text { text: qsTr("sessions"); color: Theme.subtext; font.pixelSize: 10 }
                    }
                }

                // ---- session table (collapsible) ----------------------------
                Text {
                    id: expandedHint
                    property bool expanded: root.expandedUid === Number(modelData.uid)
                    text: expanded ? qsTr("Hide sessions") : qsTr("Show sessions")
                    color: Theme.accent
                    font.pixelSize: 11
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.expandedUid = expanded ? -1 : Number(modelData.uid)
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    visible: expandedHint.expanded
                    opacity: visible ? 1 : 0
                    Behavior on opacity { NumberAnimation { duration: 160 } }

                    Repeater {
                        model: modelData.sessions ?? []
                        delegate: Rectangle {
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            height: 46
                            radius: Theme.radiusSmall
                            color: Theme.panel

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                spacing: 10
                                Badge {
                                    text: String(modelData.active === true ? qsTr("active") : modelData.state ?? "—")
                                    tint: modelData.active === true ? Theme.success : Theme.subtext
                                }
                                Text {
                                    text: qsTr("#%1").arg(modelData.id)
                                    color: Theme.text
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                }
                                Badge { text: String(modelData.class ?? "?"); tint: root.classColor(String(modelData.class)) }
                                Badge {
                                    visible: String(modelData.type ?? "").length > 0
                                    text: String(modelData.type)
                                    tint: Theme.subtext
                                }
                                Text {
                                    visible: String(modelData.seat ?? "").length > 0
                                    text: qsTr("seat %1").arg(modelData.seat)
                                    color: Theme.subtext
                                    font.pixelSize: 11
                                }
                                Text {
                                    visible: String(modelData.display ?? "").length > 0
                                    text: String(modelData.display)
                                    color: Theme.subtext
                                    font.pixelSize: 11
                                }
                                Text {
                                    visible: Number(modelData.vt ?? 0) > 0
                                    text: qsTr("vt%1").arg(modelData.vt)
                                    color: Theme.subtext
                                    font.pixelSize: 11
                                }
                                Text {
                                    visible: String(modelData.service ?? "").length > 0
                                    text: String(modelData.service)
                                    color: Theme.subtext
                                    font.pixelSize: 11
                                    elide: Text.ElideRight
                                }
                                Badge {
                                    visible: modelData.remote === true
                                    text: qsTr("remote")
                                    tint: Theme.warning
                                }
                                Item { Layout.fillWidth: true }
                            }
                        }
                    }

                    Text {
                        visible: (modelData.sessions ?? []).length === 0
                        text: qsTr("No sessions for this user.")
                        color: Theme.subtext
                        font.pixelSize: 11
                    }
                }
            }
        }
    }
}

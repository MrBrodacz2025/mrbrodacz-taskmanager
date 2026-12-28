import QtQuick
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// Sortable table header. columns: [{ key, label, weight, minWidth, align }]
// Cells are positioned from the component's own width instead of layout
// attached properties: a Layout.preferredWidth that reads the parent layout's
// width makes Qt Quick Layouts report a recursive rearrange.
// sortRequested(key) lets the C++ model reorder rows itself.
Item {
    id: root
    property var columns: []
    property string sortKey: ""
    property bool sortAscending: true
    property int cellHeight: 34
    property int cellSpacing: 12
    signal sortRequested(string key)

    implicitHeight: cellHeight

    readonly property var cellWidths: {
        const out = []
        let sum = 0
        for (const c of columns)
            sum += (c.weight || 1)
        for (let i = 0; i < columns.length; ++i) {
            const c = columns[i]
            const share = sum > 0 ? width * (c.weight || 1) / sum : 0
            out.push(Math.max(c.minWidth || 60, share))
        }
        return out
    }
    readonly property var cellOffsets: {
        const out = []
        let x = 0
        for (let i = 0; i < cellWidths.length; ++i) {
            out.push(x)
            x += cellWidths[i] + cellSpacing
        }
        return out
    }

    function isSortable(i) {
        const c = columns[i]
        return c !== undefined && c.key !== undefined && c.key !== ""
    }
    function isActive(i) {
        return isSortable(i) && sortKey === columns[i].key
    }

    Repeater {
        model: root.columns.length
        delegate: Item {
            required property int index
            x: root.cellOffsets[index]
            width: root.cellWidths[index]
            height: root.cellHeight
            anchors.verticalCenter: parent.verticalCenter
            readonly property bool active: root.isActive(index)
            opacity: !root.isSortable(index) ? 0.6 : (active || area.containsMouse ? 1 : 0.85)
            Behavior on opacity { NumberAnimation { duration: Theme.animMs } }

            Row {
                id: content
                spacing: 5
                x: root.columns[index].align === "right" ? parent.width - width : 0
                anchors.verticalCenter: parent.verticalCenter

                Text {
                    text: root.columns[index].label
                    font.pixelSize: 12
                    font.bold: true
                    color: parent.parent.active ? Theme.accent : Theme.subtext
                    anchors.verticalCenter: parent.verticalCenter
                }
                Kirigami.Icon {
                    visible: parent.parent.active
                    source: root.sortAscending ? "arrow-up" : "arrow-down"
                    fallback: "arrow-up"
                    isMask: true
                    color: Theme.accent
                    width: 12
                    height: 12
                    anchors.verticalCenter: parent.verticalCenter
                }
            }

            MouseArea {
                id: area
                anchors.fill: parent
                hoverEnabled: true
                enabled: root.isSortable(index)
                cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: root.sortRequested(root.columns[index].key)
            }
        }
    }
}

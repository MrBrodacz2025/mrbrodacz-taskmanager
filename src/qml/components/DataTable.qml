import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// Virtualized data table per docs/EXPANSION_PLAN.md §5.5. Wraps a ListView
// (reuseItems + StopAtBounds + cacheBuffer + ScrollBar) under the shared
// TableHead so new long tables (Apps, Connections, Sensors, Diagnostics, …)
// never re-implement the boilerplate and never instantiate a QML sort/filter
// proxy (that type broke under Qt 6.10/6.12 — project memory).
//
// Deliberately model-agnostic and side-effect-free:
//  * Sorting/filtering stays in the C++ model. The consumer forwards
//    sortRequested(key) to the model, which reorders its view_ index array;
//    the ListView simply re-renders the (already ordered) rows.
//  * Cell text comes from the `cellValue(rowIndex, key)` function the consumer
//    supplies, so this component touches no context property and no role names.
// Header and body share one column-geometry computation, so columns align.
Rectangle {
    id: root

    property alias model: view.model
    // columns: [{ key, label, weight, minWidth, align }] — same shape as TableHead.
    property var columns: []
    // Consumer resolver: (rowIndex, key) => display string. Required to render.
    property var cellValue: function (rowIndex, key) { return "" }
    property string sortKey: ""
    property bool sortAscending: true
    property int rowHeight: 40
    property int maxContentHeight: 480

    signal sortRequested(string key)

    radius: Theme.radius
    color: Theme.card
    border.width: 1
    border.color: Theme.outline
    clip: true
    implicitWidth: 480
    implicitHeight: 24 + head.implicitHeight + 1 + Math.min(view.contentHeight, root.maxContentHeight)

    // Column geometry is read from the header instance below instead of being
    // recomputed here: TableHead derives cellWidths/cellOffsets from its own
    // width and cellSpacing, and it is laid out with Layout.fillWidth inside the
    // same 12 px margins, so both rows and header use literally the same numbers.
    // Duplicating the math would silently misalign columns the moment a gutter,
    // margin or minWidth rule changed in one of the two places.

    ColumnLayout {
        anchors { fill: parent; leftMargin: 12; rightMargin: 12; topMargin: 12; bottomMargin: 12 }
        spacing: 6

        TableHead {
            id: head
            Layout.fillWidth: true
            columns: root.columns
            sortKey: root.sortKey
            sortAscending: root.sortAscending
            onSortRequested: (key) => root.sortRequested(key)
        }
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.outline }

        ListView {
            id: view
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 2
            reuseItems: true
            boundsBehavior: Flickable.StopAtBounds
            cacheBuffer: 600
            clip: true
            // Qualified attached scope: QtQuick.Controls is imported as QQC in this
            // file, so the unqualified "ScrollBar.vertical" used here before did not
            // resolve (qmllint: "unknown attached property scope ScrollBar").
            QQC.ScrollBar.vertical: QQC.ScrollBar { width: 8; policy: QQC.ScrollBar.AsNeeded }

            delegate: Item {
                id: rowItem
                required property int index
                width: view.width
                height: root.rowHeight

                Rectangle {
                    id: alt
                    anchors.fill: parent
                    anchors.margins: -1
                    radius: 8
                    color: rowHover.containsMouse ? Theme.cardHover : "transparent"
                    Behavior on color { ColorAnimation { duration: Theme.animMs } }
                }
                MouseArea {
                    id: rowHover
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.NoButton
                }

                Repeater {
                    model: root.columns.length
                    delegate: Item {
                        id: cell
                        required property int index // column index (shadows row; disambiguate via id)
                        x: head.cellOffsets[index]
                        width: head.cellWidths[index]
                        height: rowItem.height

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width
                            elide: Text.ElideRight
                            text: String(root.cellValue(rowItem.index, root.columns[cell.index].key))
                            font.pixelSize: 13
                            color: Theme.text
                            horizontalAlignment: root.columns[cell.index].align === "right" ? Text.AlignRight : Text.AlignLeft
                        }
                    }
                }
            }
        }
    }
}

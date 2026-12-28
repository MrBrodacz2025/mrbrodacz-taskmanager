import QtQuick
import QtQuick.Layouts
import org.mrbrodacz.taskmanager

// Uniform scaffold for every expanded section page (design 2.0): a PageHeader
// (title/subtitle + actions), an optional toolbar row (refresh button, search
// field, plus a free slot for a range picker or filters), then the page body.
// Keeping the chrome here means new pages only declare their content and stay
// visually consistent. The shell holds no data of its own — refreshRequested()
// and queryText are forwarded to the consumer's model.
ColumnLayout {
    id: root

    property string title: ""
    property string subtitle: ""
    property bool showRefresh: false
    property bool showSearch: false
    property string refreshText: qsTr("Refresh")
    property string searchPlaceholder: qsTr("Search…")
    // Live search text; consumers bind model filtering to it.
    readonly property string queryText: search.text

    // Named slots (default property = page body).
    property alias headerActions: header.actionsData
    property alias toolbarExtra: toolbarRight.data
    default property alias content: body.data

    spacing: Theme.gridSpacing

    PageHeader {
        id: header
        title: root.title
        subtitle: root.subtitle
    }

    // Toolbar row: only rendered when at least one control is present so pages
    // that use neither refresh nor search nor extra filters keep a clean header.
    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        visible: root.showRefresh || root.showSearch || toolbarRight.children.length > 0

        ToolbarButton {
            visible: root.showRefresh
            text: root.refreshText
            iconSource: "view-refresh"
            onClicked: root.refreshRequested()
        }
        SearchField {
            id: search
            visible: root.showSearch
            placeholder: root.searchPlaceholder
            Layout.preferredWidth: 280
        }
        Item { Layout.fillWidth: true }
        RowLayout { id: toolbarRight; spacing: 10 }
    }

    ColumnLayout {
        id: body
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: Theme.gridSpacing
    }

    signal refreshRequested()
}

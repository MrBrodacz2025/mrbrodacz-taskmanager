import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager

// One installed-package row (mockup 06, docs/EXPANSION_PLAN.md).
// Used as the delegate when `model: Packages` is bound; the view injects the
// PackageModel roles as required properties (Qt 6 delegate pattern — the legacy
// `model.<role>` context object is not reliably in scope at a component root).
// PackageModel::roleNames():
//   name, version, arch, summary, sizeKb (qint64), origin ("rpm"|"flatpak"),
//   installEpoch, security (bool)
Rectangle {
    id: root
    property bool selected: false
    signal clicked()

    // Roles supplied by the ListView from PackageModel.
    required property string name
    required property string version
    required property string origin
    required property string summary
    required property real sizeKb
    required property bool security

    readonly property string pkgName:    String(name    ?? "")
    readonly property string pkgVersion: String(version ?? "")
    readonly property string pkgOrigin:  String(origin  ?? "rpm")
    readonly property bool   isSecurity: security === true
    readonly property string sizeText: {
        const kb = Number(sizeKb ?? 0)
        if (kb <= 0) return "—"
        return App.fmtBytes(kb * 1024)
    }

    Layout.fillWidth: true
    implicitHeight: 52
    radius: Theme.radiusSmall
    color: selected ? Qt.alpha(Theme.accent, 0.12) : "transparent"
    Behavior on color { ColorAnimation { duration: Theme.animMs } }

    RowLayout {
        anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
        spacing: 10

        // package icon
        Kirigami.Icon {
            Layout.preferredWidth: 24; Layout.preferredHeight: 24
            source: root.pkgOrigin === "flatpak" ? "application-x-flatpak" : "package-x-generic"
            fallback: "package-x-generic"
            isMask: true
            color: root.pkgOrigin === "flatpak" ? Theme.wifiColor : Theme.accent
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1
            Text {
                text: root.pkgName
                font.pixelSize: 13; color: Theme.text
                Layout.fillWidth: true; elide: Text.ElideRight
            }
            Text {
                visible: String(root.summary ?? "").length > 0
                text: String(root.summary)
                font.pixelSize: 11; color: Theme.subtext
                Layout.fillWidth: true; elide: Text.ElideRight
            }
        }

        // version
        Text {
            text: root.pkgVersion
            font.family: "monospace"; font.pixelSize: 11; color: Theme.subtext
            Layout.preferredWidth: 130; horizontalAlignment: Text.AlignRight
            elide: Text.ElideLeft
        }

        // size
        Text {
            text: root.sizeText
            font.family: "monospace"; font.pixelSize: 11; color: Theme.subtext
            Layout.preferredWidth: 76; horizontalAlignment: Text.AlignRight
        }

        // origin badge
        Badge {
            text: root.pkgOrigin === "flatpak" ? "Flatpak" : "RPM"
            tint: root.pkgOrigin === "flatpak" ? Theme.wifiColor : Theme.subtext
        }

        // security-update flag (§4 row 34)
        Badge {
            visible: root.isSecurity
            text: qsTr("Update")
            tint: Theme.warning
        }
    }

    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
}

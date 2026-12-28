import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.mrbrodacz.taskmanager
import "../components"

// System-security posture page — mockup 04 (docs/EXPANSION_PLAN.md §1.1, §4).
// Read-only: the app never enables or disables a protection (owner rule).
// SecurityModel probes run on first visibility (not on a timer).
Flickable {
    id: root

    Component.onCompleted: Security.refresh()

    contentHeight: col.height + 2 * Theme.pageMargin
    boundsBehavior: Flickable.DragOverBounds
    clip: true

    ColumnLayout {
        id: col
        x: Theme.pageMargin
        y: Theme.pageMargin
        width: root.width - 2 * Theme.pageMargin
        spacing: Theme.gridSpacing

        PageHeader {
            title: qsTr("Security")
            subtitle: qsTr("SELinux, firewall and Secure Boot status")
            actionsData: [secRefreshBtn]
        }

        ToolbarButton {
            id: secRefreshBtn
            text: qsTr("Re-check")
            iconSource: "view-refresh"
            enabled: !Security.busy
            onClicked: Security.refresh()
        }

        // lastError
        Text {
            visible: Security.lastError.length > 0
            text: Security.lastError
            font.pixelSize: 11; color: Theme.danger; Layout.fillWidth: true
        }

        // ---- protection rows ---------------------------------------------------
        SectionTitle { text: qsTr("Protections") }

        GridLayout {
            Layout.fillWidth: true
            columns: root.width > 900 ? 3 : 1
            rowSpacing: Theme.gridSpacing
            columnSpacing: Theme.gridSpacing

            // SELinux (§4 row 8 equivalent for security: unknown = not readable)
            ProtectionRow {
                Layout.fillWidth: true
                title: qsTr("SELinux")
                known: Security.selinuxKnown
                ok: Security.selinuxKnown
                    && (Security.selinux === "Enforcing" || Security.selinux === "enforcing")
                detail: Security.selinuxKnown ? Security.selinux : ""
                hint: Security.selinuxKnown ? "" :
                    qsTr("SELinux mode is not readable without root or getenforce.")
            }

            // firewalld
            ProtectionRow {
                Layout.fillWidth: true
                title: qsTr("Firewall")
                known: Security.firewallKnown
                ok: Security.firewallKnown && Security.firewallState === "active"
                detail: {
                    if (!Security.firewallKnown) return ""
                    const s = Security.firewallState
                    const z = Security.firewallZone
                    return z.length > 0
                        ? qsTr("%1 · zone: %2").arg(s).arg(z)
                        : s
                }
                hint: Security.firewallKnown ? "" :
                    qsTr("firewalld status requires `systemctl is-active firewalld`.")
            }

            // Secure Boot
            ProtectionRow {
                Layout.fillWidth: true
                title: qsTr("Secure Boot")
                known: Security.secureBootKnown
                ok: Security.secureBootKnown && Security.secureBoot === "enabled"
                detail: Security.secureBootKnown ? Security.secureBoot : ""
                hint: Security.secureBootKnown ? "" :
                    qsTr("EFI variable SecureBoot is not readable in BIOS/legacy boot mode.")
            }
        }

        // ---- open KDE settings button ------------------------------------------
        SectionTitle { text: qsTr("Manage in KDE System Settings") }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            Text {
                text: qsTr("This app does not enable or disable security features. Use the official KDE panels to manage SELinux, firewall and Secure Boot.")
                font.pixelSize: 12; color: Theme.subtext
                Layout.fillWidth: true; wrapMode: Text.WordWrap
            }
            ToolbarButton {
                text: qsTr("Open System Settings")
                iconSource: "configure"
                onClicked: Security.openSystemSettings()
            }
        }

        // ---- recent security events --------------------------------------------
        SectionTitle { text: qsTr("Recent security events") }

        EventMiniList {
            Layout.fillWidth: true
            emptyText: Journal.count === 0
                ? qsTr("No journal entries loaded. Visit the Event Log page to load journal data.")
                : qsTr("No recent security events")
        }

        Item { Layout.preferredHeight: Theme.pageMargin }
    }
}

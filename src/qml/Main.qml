import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import "components"
import "pages"

Kirigami.ApplicationWindow {
    id: window

    title: qsTr("MrBrodacz Task Manager")
    width: parseInt(App.env("MTM_W") || "0") > 0 ? parseInt(App.env("MTM_W")) : 1280
    height: parseInt(App.env("MTM_H") || "0") > 0 ? parseInt(App.env("MTM_H")) : 800
    minimumWidth: 900
    minimumHeight: 600
    visible: true
    pageStack.visible: false // custom body instead of the page-stack navigation

    property int currentPage: 0
    // Gaming page section (mockup 01 aliases 12a/12b/12c share one GamingPage).
    // Sidebar entries for overlay/obs/optimize set this before navigating.
    property string gamingSection: "gaming"
    property var pageNames: [
        qsTr("Dashboard"), qsTr("Processes"), qsTr("Performance"),
        qsTr("CPU"), qsTr("Memory"), qsTr("Swap"), qsTr("GPU"), qsTr("VRAM"),
        qsTr("Disks"), qsTr("Ethernet"), qsTr("Wi-Fi"), qsTr("Temperatures"),
        qsTr("Gaming"), qsTr("Autostart"), qsTr("Services"), qsTr("Event Log"),
        qsTr("Users"), qsTr("Settings"),
        qsTr("Power"), qsTr("Security"), qsTr("Apps")
    ]

    onClosing: (close) => { if (App.aboutToClose()) close.accepted = false }

    background: Rectangle { color: Theme.background }

    // Basic controls paint from the item palette; push the app theme down the
    // item tree so dialogs, menus and spin boxes never inherit the light
    // system scheme. Re-applied whenever the theme or accent changes.
    function applyControlPalette() {
        const pal = contentItem.palette
        pal.window = Theme.panel
        pal.background = Theme.background
        pal.base = Theme.card
        pal.alternateBase = Theme.cardHover
        pal.button = Theme.card
        pal.text = Theme.text
        pal.windowText = Theme.text
        pal.buttonText = Theme.text
        pal.mid = Theme.outline
        pal.midlight = Theme.cardHover
        pal.light = Theme.cardHover
        pal.dark = Theme.background
        pal.shadow = "#000000"
        pal.highlight = Theme.accent
        pal.highlightedText = "#FFFFFF"
        pal.placeholderText = Theme.subtext
        pal.brightText = Theme.danger
        pal.toolTipBase = Theme.panel
        pal.toolTipText = Theme.text
        pal.link = Theme.accent
    }
    Connections {
        target: Settings
        function onThemeChanged() { window.applyControlPalette() }
        function onAccentChanged() { window.applyControlPalette() }
    }

    function sidebarNav(i) {
        if (i < 0 || i >= window.pageNames.length) return
        window.currentPage = i
        pages.ensureLoaded(i)
        if (Settings.rememberLastPage)
            Settings.lastPage = i
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 0
        spacing: 0

        Sidebar {
            id: sidebar
            Layout.fillHeight: true
            Layout.preferredWidth: implicitWidth
            currentIndex: window.currentPage
            activeSection: window.gamingSection
            onSelected: (i) => {
                // Read section before navigating so GamingPage sees the right value on load.
                window.gamingSection = sidebar.pendingSection
                window.sidebarNav(i)
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            // soft top glow tied to the accent color
            Rectangle {
                anchors { top: parent.top; left: parent.left; right: parent.right }
                height: 180
                visible: Theme.dark
                gradient: Gradient {
                    orientation: Gradient.Vertical
                    GradientStop { position: 0.0; color: Qt.alpha(Theme.accent, 0.05) }
                    GradientStop { position: 1.0; color: "transparent" }
                }
            }

            Item {
                id: pages
                anchors.fill: parent
                // Which pages have been visited and must stay instantiated.
                // This used to be an int bitmask, but JS bitwise operators are
                // 32-bit signed: `1 << i` silently repeats from i >= 31 and
                // would make later pages unloadable. The list grows with
                // pageNames and has no such ceiling.
                property var seenPages: [true] // page 0 loads immediately

                function ensureLoaded(i) {
                    if (i < 0 || i >= window.pageNames.length) return
                    if (pages.seenPages[i] === true) return
                    const next = pages.seenPages.slice()
                    next.length = window.pageNames.length
                    next[i] = true
                    // Must reassign: mutating an array held in a property var
                    // does not notify, so the Loaders would never activate.
                    pages.seenPages = next
                }

                Repeater {
                    model: window.pageNames.length
                    Loader {
                        anchors.fill: parent
                        active: pages.seenPages[index] === true
                        visible: window.currentPage === index
                        opacity: visible ? 1 : 0
                        sourceComponent: pages.pageSources[index]
                        Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
                    }
                }

                property var pageSources: [
                    desktopComp, processesComp, performanceComp,
                    cpuComp, ramComp, swapComp, gpuComp, vramComp,
                    disksComp, ethernetComp, wifiComp, temperaturesComp,
                    gamingComp, autostartComp, servicesComp, journalComp,
                    usersComp, settingsComp, powerComp, securityComp, appsComp
                ]

                Component { id: desktopComp; DesktopPage { onNavigate: (p) => window.sidebarNav(p) } }
                Component { id: processesComp; ProcessesPage {} }
                Component { id: performanceComp; PerformancePage {} }
                Component { id: cpuComp; CpuPage { onNavigate: (p) => window.sidebarNav(p) } }
                Component { id: ramComp; RamPage {} }
                Component { id: swapComp; SwapPage {} }
                Component { id: gpuComp; GpuPage {} }
                Component { id: vramComp; VramPage {} }
                Component { id: disksComp; DisksPage {} }
                Component { id: ethernetComp; EthernetPage {} }
                Component { id: wifiComp; WifiPage {} }
                Component { id: temperaturesComp; HardwarePage {} }
                Component { id: gamingComp; GamingPage { section: window.gamingSection } }
                Component { id: autostartComp; AutostartPage {} }
                Component { id: servicesComp; ServicesPage {} }
                Component { id: journalComp; JournalPage {} }
                Component { id: usersComp; UsersPage {} }
                Component { id: settingsComp; SettingsPage {} }
                Component { id: powerComp; PowerPage {} }
                Component { id: securityComp; SecurityPage {} }
                Component { id: appsComp; AppsPage {} }
            }
        }
    }

    // ---- headless kit verification aid ------------------------------------
    // MTM_SMOKE_KIT=1 instantiates the shared foundation components (DataTable,
    // SectionPageShell, UnavailableNotice) and feeds them live Monitor data.
    // They ship before the pages that will adopt them, so without this hook
    // nothing proves they can be created or that their bindings resolve; any QML
    // creation/binding error lands on stderr, which the offscreen smoke test
    // asserts stays empty. MTM_KIT_VIS=1 additionally puts the kit on top of the
    // window so MTM_SHOT captures rendered proof. Off-screen and invisible by
    // default, so it cannot affect the real UI.
    Loader {
        id: kit
        active: App.env("MTM_SMOKE_KIT") === "1"
        visible: App.env("MTM_KIT_VIS") === "1"
        z: 1000
        x: visible ? 24 : -20000
        y: 24
        width: 900
        height: 780
        sourceComponent: kitComp
        onLoaded: console.info("MTM_KIT instantiated rows=%1".arg(Monitor.sensors.sensors.length))
    }

    Component {
        id: kitComp
        SectionPageShell {
            id: kitShell
            title: qsTr("Component kit")
            subtitle: qsTr("Foundation components bound to live collector data")
            showRefresh: true
            showSearch: true
            width: 900

            // one real sort round-trip: the shell forwards the query text and the
            // table asks for a column, exactly as a consumer page will.
            DataTable {
                Layout.fillWidth: true
                model: Monitor.sensors.sensors
                columns: [
                    { key: "label", label: qsTr("Sensor"), weight: 2, minWidth: 120 },
                    { key: "chip", label: qsTr("Chip"), weight: 1, minWidth: 90 },
                    { key: "kind", label: qsTr("Kind"), weight: 1, minWidth: 80 },
                    { key: "value", label: qsTr("Value"), weight: 1, minWidth: 70, align: "right" }
                ]
                cellValue: function (rowIndex, key) {
                    const s = Monitor.sensors.sensors[rowIndex]
                    if (s === undefined) return ""
                    if (key === "value") return App.fmtTemp(Number(s.value))
                    return String(s[key] || "")
                }
                sortKey: kitSortKey
                sortAscending: kitSortAscending
                onSortRequested: (key) => kitShell.sortColumn(key)
            }

            UnavailableNotice {
                Layout.fillWidth: true
                title: qsTr("Fan RPM")
                reason: qsTr("No fan sensor is exposed")
                hint: qsTr("A motherboard sensor driver exporting fan channels (it87, nct677x) would add them.")
            }

            // consumer-side state the kit stands in for
            property string kitSortKey: ""
            property bool kitSortAscending: true
            function sortColumn(key) {
                kitShell.kitSortAscending = kitShell.kitSortKey === key ? !kitShell.kitSortAscending : true
                kitShell.kitSortKey = key
            }
        }
    }

    Component.onCompleted: {
        window.applyControlPalette()
        pages.ensureLoaded(0)
        // headless verification aid: MTM_SMOKE_PAGES=1 instantiates every page at startup
        if (App.env("MTM_SMOKE_PAGES") === "1")
            for (let i = 1; i < window.pageNames.length; ++i)
                pages.ensureLoaded(i)
        App.registerWindow(window)
        const restored = Settings.rememberLastPage ? Settings.lastPage : 0
        if (restored > 0 && restored < window.pageNames.length)
            window.sidebarNav(restored)
    }

    // visual verification aid: MTM_SHOT=/path.png grabs the window after MTM_SHOT_DELAY ms
    property string shotPath: App.env("MTM_SHOT")
    property int shotPage: parseInt(App.env("MTM_SHOT_PAGE") || "0")
    property int shotDelay: parseInt(App.env("MTM_SHOT_DELAY") || "9000")
    Timer {
        running: window.shotPath !== ""
        interval: window.shotDelay
        repeat: false
        onTriggered: {
            if (window.shotPath !== "" || window.shotPage > 0) window.sidebarNav(window.shotPage)
            shotGrab.restart()
        }
    }
    Timer {
        id: shotGrab
        interval: 600 // let the page fade-in finish before grabbing
        onTriggered: if (App.saveScreenshot(window.shotPath)) Qt.quit()
    }

    // keyboard shortcuts: Alt+1..9,0 switch the first ten pages
    Shortcut { sequence: "Alt+1"; onActivated: window.sidebarNav(0) }
    Shortcut { sequence: "Alt+2"; onActivated: window.sidebarNav(1) }
    Shortcut { sequence: "Alt+3"; onActivated: window.sidebarNav(2) }
    Shortcut { sequence: "Alt+4"; onActivated: window.sidebarNav(3) }
    Shortcut { sequence: "Alt+5"; onActivated: window.sidebarNav(4) }
    Shortcut { sequence: "Alt+6"; onActivated: window.sidebarNav(5) }
    Shortcut { sequence: "Alt+7"; onActivated: window.sidebarNav(6) }
    Shortcut { sequence: "Alt+8"; onActivated: window.sidebarNav(7) }
    Shortcut { sequence: "Alt+9"; onActivated: window.sidebarNav(8) }
    Shortcut { sequence: "Alt+0"; onActivated: window.sidebarNav(9) }
    Shortcut { sequence: "Ctrl+Alt+1"; onActivated: window.sidebarNav(10) }
    Shortcut { sequence: "Ctrl+Alt+2"; onActivated: window.sidebarNav(11) }
    Shortcut { sequence: "Ctrl+Alt+3"; onActivated: window.sidebarNav(12) }
    Shortcut { sequence: "Ctrl+Alt+4"; onActivated: window.sidebarNav(13) }
    Shortcut { sequence: "Ctrl+Alt+5"; onActivated: window.sidebarNav(14) }
    Shortcut { sequence: "Ctrl+Alt+6"; onActivated: window.sidebarNav(15) }
    Shortcut { sequence: "Ctrl+Alt+7"; onActivated: window.sidebarNav(16) }
    Shortcut { sequence: "Ctrl+Alt+8"; onActivated: window.sidebarNav(17) }
    Shortcut { sequence: "Alt+Right"; onActivated: window.sidebarNav(window.currentPage + 1) }
    Shortcut { sequence: "Alt+Left"; onActivated: window.sidebarNav(window.currentPage - 1) }

    // Ctrl+B collapses/expands the navigation rail
    Shortcut {
        sequence: "Ctrl+B"
        onActivated: sidebar.setExpanded(!sidebar.expanded)
    }
}

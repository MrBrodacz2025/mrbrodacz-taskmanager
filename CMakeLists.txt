cmake_minimum_required(VERSION 3.22)
project(MrBrodaczTaskManager VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Quick QuickControls2 Qml DBus Concurrent Network Sql)
qt_standard_project_setup(REQUIRES 6.5)

# Optional: translations (qt6-linguist). Without it the app still builds (EN + PL .qm skipped).
find_package(Qt6 COMPONENTS LinguistTools QUIET)
find_package(Qt6 COMPONENTS Test QUIET)

qt_add_executable(mrbrodacz-taskmanager
    src/main.cpp
    src/AppController.h              src/AppController.cpp
    src/core/SystemMonitor.h         src/core/SystemMonitor.cpp
    src/core/CpuCollector.h          src/core/CpuCollector.cpp
    src/core/MemCollector.h          src/core/MemCollector.cpp
    src/core/DiskCollector.h         src/core/DiskCollector.cpp
    src/core/NetCollector.h          src/core/NetCollector.cpp
    src/core/SensorsCollector.h      src/core/SensorsCollector.cpp
    src/core/GpuCollector.h          src/core/GpuCollector.cpp
    src/core/ProcessModel.h          src/core/ProcessModel.cpp
    src/core/GameMonitor.h           src/core/GameMonitor.cpp
    src/core/AutostartModel.h        src/core/AutostartModel.cpp
    src/core/ServiceModel.h          src/core/ServiceModel.cpp
    src/core/DBusRows.h
    src/core/JournalModel.h          src/core/JournalModel.cpp
    src/core/UserSessionModel.h      src/core/UserSessionModel.cpp
    src/core/GameSuiteModel.h        src/core/GameSuiteModel.cpp
    src/core/PackageModel.h          src/core/PackageModel.cpp
    src/core/SecurityModel.h         src/core/SecurityModel.cpp
    src/core/PowerProfileModel.h     src/core/PowerProfileModel.cpp
    src/core/SettingsController.h    src/core/SettingsController.cpp
    src/core/Notifier.h              src/core/Notifier.cpp
    src/core/HistoryStore.h          src/core/HistoryStore.cpp
    src/core/HistoryQueryModel.h     src/core/HistoryQueryModel.cpp
    src/core/PolkitRunner.h          src/core/PolkitRunner.cpp
    src/ui/LineChartItem.h           src/ui/LineChartItem.cpp
    src/platform/Platform.h          src/platform/Platform.cpp
    src/platform/PlatformTypes.h
    src/platform/TelemetrySources.h
)

# One directory per operating system, selected at configure time: porting means adding
# a backend here, never editing a collector. With no matching backend the app still
# builds and runs, and every panel reports itself unavailable.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(mrbrodacz-taskmanager PRIVATE
        src/platform/linux/LinuxSources.h
        src/platform/linux/LinuxSources.cpp
    )
endif()

target_include_directories(mrbrodacz-taskmanager PRIVATE src src/ui)
target_compile_definitions(mrbrodacz-taskmanager PRIVATE MTM_VERSION="${PROJECT_VERSION}")
target_link_libraries(mrbrodacz-taskmanager PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus Qt6::Concurrent Qt6::Network Qt6::Sql
)

set_source_files_properties(src/qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(mrbrodacz-taskmanager
    URI org.mrbrodacz.taskmanager
    VERSION 1.0
    QML_FILES
        src/qml/Main.qml
        src/qml/Theme.qml
        src/qml/components/Sidebar.qml
        src/qml/components/MiniMeter.qml
        src/qml/components/StatCard.qml
        src/qml/components/Badge.qml
        src/qml/components/SectionTitle.qml
        src/qml/components/AnimatedNumber.qml
        src/qml/components/Meter.qml
        src/qml/components/PageHeader.qml
        src/qml/components/SummaryCard.qml
        src/qml/components/ResourceCard.qml
        src/qml/components/Panel.qml
        src/qml/components/KVRow.qml
        src/qml/components/InfoRow.qml
        src/qml/components/RangePicker.qml
        src/qml/components/NavPill.qml
        src/qml/components/SwitchPill.qml
        src/qml/components/ToolbarButton.qml
        src/qml/components/SearchField.qml
        src/qml/components/SelectField.qml
        src/qml/components/DarkComboBox.qml
        src/qml/components/GameCard.qml
        src/qml/components/SpinField.qml
        src/qml/components/ToggleRow.qml
        src/qml/components/StatusDot.qml
        src/qml/components/Chip.qml
        src/qml/components/IconBadge.qml
        src/qml/components/TableHead.qml
        src/qml/components/DataTable.qml
        src/qml/components/UnavailableNotice.qml
        src/qml/components/SectionPageShell.qml
        src/qml/components/NavGroup.qml
        src/qml/components/Toast.qml
        src/qml/components/FormDialog.qml
        src/qml/components/SegmentedTabs.qml
        src/qml/components/AccentSwatch.qml
        src/qml/components/ThemeThumb.qml
        src/qml/components/IntegrationBadge.qml
        src/qml/components/SensorTable.qml
        src/qml/components/SensorGroupRow.qml
        src/qml/components/ProfileCard.qml
        src/qml/components/ProtectionRow.qml
        src/qml/components/EventMiniList.qml
        src/qml/components/AppRow.qml
        src/qml/components/AppDetailPanel.qml
        src/qml/components/ConfirmRemoveDialog.qml
        src/qml/components/SeverityCards.qml
        src/qml/components/JournalDetailPanel.qml
        src/qml/pages/DesktopPage.qml
        src/qml/pages/ProcessesPage.qml
        src/qml/pages/PerformancePage.qml
        src/qml/pages/CpuPage.qml
        src/qml/pages/RamPage.qml
        src/qml/pages/SwapPage.qml
        src/qml/pages/GpuPage.qml
        src/qml/pages/VramPage.qml
        src/qml/pages/DisksPage.qml
        src/qml/pages/EthernetPage.qml
        src/qml/pages/WifiPage.qml
        src/qml/pages/GamingPage.qml
        src/qml/pages/AutostartPage.qml
        src/qml/pages/ServicesPage.qml
        src/qml/pages/HardwarePage.qml
        src/qml/pages/UsersPage.qml
        src/qml/pages/JournalPage.qml
        src/qml/pages/SettingsPage.qml
        src/qml/pages/PowerPage.qml
        src/qml/pages/SecurityPage.qml
        src/qml/pages/AppsPage.qml
    RESOURCES
        resources/icons/app.svg
)

if(Qt6LinguistTools_FOUND)
    # Any i18n/*.ts is compiled in; the runtime discovers which codes exist, so a new
    # language never needs a CMake or QML edit. CONFIGURE_DEPENDS re-globs on rebuild.
    file(GLOB TRANSPORT_TS_FILES CONFIGURE_DEPENDS i18n/*.ts)
    qt_add_translations(mrbrodacz-taskmanager
        TS_FILES ${TRANSPORT_TS_FILES}
        RESOURCE_PREFIX /i18n
    )
endif()

install(TARGETS mrbrodacz-taskmanager DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/com.mrbrodacz.TaskManager.desktop
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/applications)
install(FILES resources/icons/app.svg
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/scalable/apps
        RENAME com.mrbrodacz.TaskManager.svg)

if(Qt6Test_FOUND)
    enable_testing()
    add_subdirectory(tests)
endif()

# MrBrodacz Task Manager — Expansion Plan (mockups 01–16)

Author: Requirements analysis stage. Date: 2026-07-27 (host clock 2026-12-27).
Scope: requirements + gap analysis only. **No file under `src/`, `tests/`, `CMakeLists.txt` or `packaging/` was modified.**

Baseline verified before writing: `cmake --build build` → rc 0; `ctest --test-dir build` → 1/1 passed;
`MTM_SMOKE_PAGES=1 QT_QPA_PLATFORM=offscreen ./build/mrbrodacz-taskmanager` → rc 0, **zero QML load errors**
(the Qt 6.10/6.12 `Sorter` load failure recorded in project memory is already fixed in the tree).

Mockups read and inspected individually: all 16 PNGs in `/tmp/mrbd-ui/01_Nowe_sekcje/` and
`/tmp/mrbd-ui/02_Funkcje_premium/`, plus `/tmp/mrbd-ui/README.txt`.

> **⚠ Sources are being edited concurrently while this analysis ran.** Between 09:55 and 10:14 the following
> files changed on disk without this stage touching them: `src/qml/Main.qml` (187→177 l.),
> `src/qml/pages/SettingsPage.qml` (374→897 l.), `src/qml/pages/AutostartPage.qml` (306→718 l.),
> `src/core/SettingsController.cpp`, `src/core/Notifier.{h,cpp}`, `src/main.cpp`, `src/AppController.{h,cpp}`,
> and components `TableHead`, `ThemeThumb`, `ToolbarButton`, `SwitchPill`, `Chip`, `IconBadge`, `SegmentedTabs`.
> **This stage wrote only `docs/EXPANSION_PLAN.md`.** Every `file:line` citation below was re-checked after the
> last observed change and still holds, but the Team Leader must **re-verify line numbers against the tree at
> the moment each implementation stage starts** — they are a moving target. The structural findings that matter
> (18 pages, `seenMask` bitmask, single sidebar group, no shortcut/backup UI, no long-history store) were all
> re-confirmed as still true at the time of writing.

---

## 0. Decisions taken by this stage (owner must confirm only if he disagrees)

| # | Ambiguity found | Decision | Why |
|---|---|---|---|
| D1 | The 12 section mockups show **four different `Tools` sidebar contents** (01: Gaming/Overlay/OBS/Optimization; 02: Temperatures/Usage/Information/Diagnostics; 03: Power management/Drivers/Diagnostics/Monitor; 04: Security/Monitor/Reports/Diagnostics). | Treat mockup sidebars as **non-authoritative**; ship the single 7-group nav in §1.1. | `README.txt`: „Ujednolić nawigację, nazwy zakładek i dostępność funkcji podczas implementacji.” (English gloss: “Unify the navigation, tab names and feature availability during implementation.” — original Polish quote from the design material) |
| D2 | Mockup 03 card `Łącznie (szacunek z czujników) 45 W` (Polish mockup label: “Total (sensor estimate) 45 W”) is literally a CPU+GPU sum. | **Never render a summed power figure.** Card becomes GPU power (`Power` page, NVML only) + a separate CPU power card that shows the unavailable state on this host. | Owner rule: never present a CPU+GPU sum as whole-system draw. Confirmed CPU power is unreadable here (§2). |
| D3 | Mockup 01 `GameMode → Profil: „Wydajność (gry)”` (Polish mockup label: “Profile: Performance (gaming)”) implies GameMode has profiles. It does not. | Replace with a real on/off switch + per-game opt-in list; the 4 app-side profiles (Gaming/Streaming/Balanced/Power Saving) live only in mockup 15's page. | Fabricating a selector that maps to nothing violates the no-dead-controls rule. |
| D4 | Mockup 01/15 show MangoHud as `Aktywny` (Polish mockup label: “Active”). | Status = **detected from a live MangoHud stats file or a game process whose cmdline contains `mangohud`**, never from "MangoHud is installed". `GameMonitor::mangohudSeen` already does the process half (`src/core/GameMonitor.h:12`). | No `~/.config/MangoHud/` and no `/tmp/mangohud*` exist on this host (§2). |
| D5 | Mockups 05/10/12/14 all need history longer than the live ring. | Single new `HistoryStore` (SQLite) is the only long-history source; live pages keep using the in-RAM `Series`. | `SystemMonitor::setHistorySeconds` is hard-clamped to `qBound(10, s, 600)` (`src/core/SystemMonitor.cpp:42`) — the ring can never hold 1 h. |
| D6 | Disk analyzer (11) and "System cleaning" (06 sidebar; Polish mockup label `Czyszczenie systemu`) both imply deletion. | Analyzer is **read-only**: size accounting + "Open in Dolphin". No delete action anywhere. | Owner rule. |
| D7 | Premium 16 shows editable keyboard shortcuts. | Scope = **application-window shortcuts only** (`Shortcut` items already in `src/qml/Main.qml:161-186`). System-wide KDE bindings are out of scope and shown as an explanatory unavailable state. | `org.kde.kglobalaccel` is on the session bus but third-party registration is not a supported API; promising it would create dead buttons. |
| D8 | Premium 13 floating mini-monitor. | Implement as a second frameless `Window`; **always-on-top is best-effort on Wayland** and must degrade to "keep above via KDE window rule" hint text, not a silent failure. | KDE Wayland has no client-side override-redirect/always-on-top guarantee. |

### 1.1 Unified navigation (7 groups, scrollable, cannot overflow)

Page ids stay the existing numeric index (`src/qml/Main.qml:20-26`); new pages append from 18.

| Group | Entries (page id) |
|---|---|
| Overview | Dashboard (0), Processes (1) |
| Performance | Monitoring (2), CPU (3), Memory (4), Swap (5), GPU (6), VRAM (7), Disks (8), Ethernet (9), Wi-Fi (10), Network connections (22), Performance history (23) |
| Hardware | Temperatures (11), Hardware information (21), Power (18), Disk space analyzer (24) |
| Gaming & media | Gaming Monitor (12), MangoHud overlay (12a), OBS streaming (12b), Game optimization (12c), Profiles and integrations (26) |
| System | Users (16), Services (14), Autostart (13), Event Log (15), Installed Apps (20), Security (19), System diagnostics (25) |
| Preferences | Desktop customization (27), Settings (17) |
| Floating | Mini monitor (window, not a page) |

`12a/12b/12c` are **nav aliases into one `GamingPage.qml` instance parameterised by `section`** — this keeps the
mockup's four nav entries without duplicating four near-identical QML files (owner rule: avoid duplicated code).

---

## 2. Gap matrix — one row per mockup

Legend: **REUSE** = use as-is · **EXTEND** = modify existing file · **ADD** = new file.

### Existing groundwork (do not re-implement)

| Existing file | Already provides | Covers mockup |
|---|---|---|
| `src/qml/pages/GamingPage.qml` (493 l.) | game list `Monitor.games.games`, Steam/MangoHud badges, GPU/VRAM/temp cards, "no game running" state (`:47-69`, `:90-121`) | 01 |
| `src/qml/pages/HardwarePage.qml` (704 l.) | sensor groups by kind incl. `motherboard` (`:18-23`), CPU/GPU/Memory/Storage sections, "Temperatures & fans" (`:511`), fan model (`:570`), empty state (`:617`), DMI block (`:641-645`) | 02, 07 |
| `src/qml/pages/JournalPage.qml` (399 l.) | priority filter, grep/unit/since, reload, export, follow (`:17-117`) | 05 |
| `src/qml/pages/UsersPage.qml` (311 l.) | `Monitor.users.users`, per-uid CPU/RAM, session rows, seat, empty state (`:13-268`) | 09 |
| `src/qml/pages/PerformancePage.qml` (939 l.) | 9 resource sub-tabs, peak/min/clock/load, RAM breakdown (`:88-294`) | 10 (live half) |
| `src/qml/pages/DesktopPage.qml` (270 l.) | CPU/RAM/GPU/disks/eth/wifi widget grid (`:54-238`) | 13, 14 |
| `src/core/SensorsCollector.{h,cpp}` | hwmon walk incl. `fan*_input` (`:61-65`), thermal_zone fallback (`:74`), kind classifier (`:21-31`), RAPL/powercap (`:97-117`), uptime, process count | 02, 03, 12 |
| `src/core/GameMonitor.{h,cpp}` | game detection, `steamRunning`, `mangohudSeen` | 01, 15 |
| `src/core/GpuCollector.{h,cpp}` | dlopen'd NVML: temp, power, powerLimit, fanPercent, VRAM, per-PID GPU usage, histories (`GpuCollector.h:16-73`) | 01, 02, 03, 07 |
| `src/core/ProcessModel.{h,cpp}` | QtConcurrent scan, terminate/renice/affinity, grouping (`ProcessModel.h:68-73`) | 08, 09, 12 |
| `src/core/ServiceModel.{h,cpp}` | user+system units over D-Bus, start/stop/enable (`ServiceModel.h:8-10`) | 04, 12 |
| `src/core/UserSessionModel.{h,cpp}` | logind `ListUsers`/`ListSessionsEx` with registered metatypes (`UserSessionModel.cpp:15-47`) | 04, 09 |
| `src/core/SettingsController.{h,cpp}` | 30 typed keys, geometry, chart colors, history snapshot (`SettingsController.h:14-52`) | 14, 16 |
| `src/AppController.{h,cpp}` | tray, `dmiField` (`AppController.cpp:193-197`), formatters, `saveScreenshot` | 07, 13 |

### Matrix

| # | Mockup file | Tab id / nav group | REUSE / EXTEND (exact paths) | ADD (new files) | Registration points | QML components |
|---|---|---|---|---|---|---|
| 01 | `01_Nowe_sekcje/01_Gaming_Monitor.png` | **12** / Gaming & media (+aliases 12a/12b/12c) | EXTEND `src/qml/pages/GamingPage.qml`; EXTEND `src/core/GameMonitor.{h,cpp}` (Steam `.acf` parse, MangoHud stats tail, gamemode D-Bus); REUSE `src/core/GpuCollector.h:22-29`, `src/core/CpuCollector.h`, `src/core/MemCollector.h` | `src/core/GameSuiteModel.{h,cpp}` (Steam library, Proton, per-game MangoHud preset, OBS detect), `src/qml/components/GameCard.qml`, `src/qml/components/IntegrationBadge.qml` | `CMakeLists.txt:17-31` (+new .cpp), `:88` (+alias comps); `src/qml/Main.qml:20-26` +`:90-96` +`:110`; `src/AppController.h:35-57` if invokables added | REUSE `StatCard`,`SummaryCard`,`ResourceCard`,`Meter`,`MiniMeter`,`Panel`,`SectionTitle`,`PageHeader`,`Badge`,`StatusDot`,`SelectField`,`SegmentedTabs`,`ToolbarButton`,`Toast`,`Chip`. ADD `GameCard`, `IntegrationBadge`, `UnavailableNotice` |
| 02 | `…/02_Temperatury_i_czujniki.png` | **11** / Hardware | EXTEND `src/qml/pages/HardwarePage.qml:511-624` (add grouped sensor table + min/max columns); EXTEND `src/core/SensorsCollector.{h,cpp}` (per-sensor min/max since start, unit field, stable ids); REUSE `Monitor.sensors.sensors/.fans/.tempHistory` | `src/qml/components/SensorTable.qml`, `src/qml/components/SensorGroupRow.qml` | `CMakeLists.txt:48-76` (2 new comps); no new page id; `src/qml/Main.qml` unchanged | REUSE `Panel`,`StatCard`,`SectionTitle`,`SearchField`,`RangePicker`,`KVRow`,`TableHead`,`Badge`,`Chip`, `LineChartItem`. ADD `SensorTable`,`SensorGroupRow` |
| 03 | `…/03_Zarzadzanie_energia.png` | **18** / Hardware | EXTEND `src/core/SensorsCollector.cpp:97-117` (report *why* power is absent); EXTEND `src/core/GpuCollector.{h,cpp}` (expose `power.min_limit/max_limit`, apply-limit via helper); REUSE `Monitor.gpu.powerWatts`, `Monitor.sensors.fans` | `src/core/PowerProfileModel.{h,cpp}` (PPD D-Bus + NVML limits), `src/core/PolkitRunner.{h,cpp}`, `src/qml/pages/PowerPage.qml`, `src/qml/components/ProfileCard.qml` | `CMakeLists.txt:7` (`Sql` not needed; `DBus` already), `:17-31` (+2 cpp), `:94` (+PowerPage.qml), `:74` (+ProfileCard); `src/qml/Main.qml:20-26`,`:90-96`, new `Component` + `Shortcut`; `src/main.cpp:80-86` `setContextProperty("Power", …)` | REUSE `ResourceCard`,`SummaryCard`,`Meter`,`ToggleRow`,`SelectField`,`SegmentedTabs`,`Panel`,`StatusDot`. ADD `ProfileCard` |
| 04 | `…/04_Bezpieczenstwo.png` | **19** / System | REUSE `src/core/ServiceModel.cpp` (firewalld unit), `src/core/UserSessionModel.cpp` (sessions), `src/core/JournalModel.cpp` (security events); EXTEND `src/core/JournalModel.{h,cpp}` (unit-set filter for severity counts) | `src/core/SecurityModel.{h,cpp}` (getenforce, firewalld state, `dnf advisory`, secure boot), `src/qml/pages/SecurityPage.qml`, `src/qml/components/ProtectionRow.qml`, `src/qml/components/EventMiniList.qml` | `CMakeLists.txt:17-31` (+1 cpp), `:77-94` (+page), `:48-76` (+2 comps); `src/main.cpp:80-86` `setContextProperty("Security", …)`; `src/qml/Main.qml` as in 18 | REUSE `StatCard`,`Panel`,`StatusDot`,`Badge`,`KVRow`,`ToolbarButton`,`TableHead`, `ListView`. ADD `ProtectionRow`,`EventMiniList` |
| 05 | `…/05_Dziennik_zdarzen.png` | **15** / System | EXTEND `src/qml/pages/JournalPage.qml` (severity count cards, live/pause pill, time-range `SelectField`, detail pane + raw message + copy); EXTEND `src/core/JournalModel.{h,cpp}` (per-priority counts, `--since` presets, raw-field dump); REUSE `Journal.*` filters (`JournalModel.h:10-15`), `App.copyToClipboard` (`AppController.h:54`) | `src/qml/components/JournalDetailPanel.qml`, `src/qml/components/SeverityCards.qml` | `CMakeLists.txt:93` (+page already listed), `:48-76` (+2 comps) | REUSE `Panel`,`TableHead`,`SearchField`,`SelectField`,`RangePicker`,`SwitchPill`,`ToolbarButton`,`Badge`,`StatusDot`,`KVRow`,`Toast`. ADD `JournalDetailPanel`,`SeverityCards` |
| 06 | `…/06_Zainstalowane_aplikacje.png` | **20** / System | REUSE `src/core/ProcessModel.cpp:116-123` QtConcurrent pattern as the template; EXTEND `src/qml/components/TableHead.qml` only if a checkbox column is needed | `src/core/PackageModel.{h,cpp}` (`rpm -qa --qf`, `flatpak list --app --columns=…`, `dnf advisory list --security`), `src/qml/pages/AppsPage.qml`, `src/qml/components/AppRow.qml`, `src/qml/components/AppDetailPanel.qml`, `src/qml/components/ConfirmRemoveDialog.qml` | `CMakeLists.txt:17-31` (+1 cpp), `:77-94` (+page), `:48-76` (+3 comps); `src/main.cpp` `setContextProperty("Packages", …)` | REUSE `Panel`,`StatCard`,`TableHead`,`SearchField`,`SegmentedTabs`,`Badge`,`Chip`,`ToolbarButton`,`FormDialog`,`Toast`, `IconBadge` (`IconBadge.qml:8-13` supports `file:` icons). ADD `AppRow`,`AppDetailPanel`,`ConfirmRemoveDialog` |
| 07 | `…/07_Informacje_sprzetowe.png` | **21** / Hardware | EXTEND `src/qml/pages/HardwarePage.qml` (keep as sensor page; move pure inventory out); REUSE `App.dmiField` (`AppController.cpp:193-197` — reads `/sys/class/dmi/id`, **confirmed world-readable here**), `Monitor.cpuBrand`, `Monitor.sensors`, `Monitor.gpu.devices` | `src/core/MachineInfoModel.{h,cpp}` (cpuinfo+cpufreq+cache, lspci, kscreen, udisks2 drives, os-release), `src/qml/pages/MachinePage.qml`, `src/qml/components/HwCard.qml`, `src/qml/components/MonitorRow.qml`, `src/core/ReportExporter.{h,cpp}` | `CMakeLists.txt:17-31` (+2 cpp), `:77-94` (+page), `:48-76` (+2 comps); `src/main.cpp` `setContextProperty("Machine", …)` | REUSE `ResourceCard`,`KVRow`,`Panel`,`SectionTitle`,`MiniMeter`,`ToolbarButton`,`Chip`. ADD `HwCard`,`MonitorRow` |
| 08 | `…/08_Polaczenia_sieciowe.png` | **22** / Performance | REUSE `src/core/NetCollector.{h,cpp}` (`interfaces`, `rxRate/txRate`, `interfaceHistory`), `Monitor.processes` for PID→name | `src/core/ConnectionModel.{h,cpp}` (`ss -tunap` + `/proc/net/{tcp,udp,tcp6,udp6}` inode fallback), `src/qml/pages/ConnectionsPage.qml`, `src/qml/components/ConnectionRow.qml`, `src/qml/components/ConnectionDetailCard.qml` | `CMakeLists.txt:17-31` (+1 cpp), `:77-94` (+page), `:48-76` (+2 comps); `src/main.cpp` `setContextProperty("Connections", …)` | REUSE `Panel`,`StatCard`,`TableHead`,`SearchField`,`SegmentedTabs`,`Badge`,`StatusDot`,`KVRow`, `LineChartItem` (interface totals only). ADD `ConnectionRow`,`ConnectionDetailCard` |
| 09 | `…/09_Uzytkownicy.png` | **16** / System | EXTEND `src/qml/pages/UsersPage.qml` (4 summary cards, selected-user detail with login time/seat/process count, per-user CPU+RAM charts, top-process table); EXTEND `src/core/UserSessionModel.{h,cpp}` (login timestamp, session type, per-user history); REUSE `users_->setProcessModel()` (`SystemMonitor.cpp:28`) | `src/qml/components/UserDetailCard.qml`, `src/qml/components/UserProcessTable.qml` | `CMakeLists.txt:48-76` (+2 comps) | REUSE `StatCard`,`Panel`,`TableHead`,`Meter`,`MiniMeter`, `LineChartItem`, `SearchField`, `StatusDot`, `Chip`, `KVRow`. ADD `UserDetailCard`,`UserProcessTable` |
| 10 | `…/10_Historia_wydajnosci.png` | **23** / Performance | EXTEND `src/core/SettingsController.{h,cpp}` (history retention + export dir keys); REUSE `src/ui/LineChartItem.h:11-27` (`windowSeconds`, `axisBytes`, dual series) | `src/core/HistoryStore.{h,cpp}` (QtSql/QSQLITE), `src/core/HistoryQueryModel.{h,cpp}`, `src/qml/pages/HistoryPage.qml`, `src/qml/components/StatTriple.qml`, `src/qml/components/CrosshairChart.qml` | `CMakeLists.txt:7` **add `Sql`** to `find_package`, `:37` add `Qt6::Sql`; `:17-31` (+2 cpp), `:77-94` (+page), `:48-76` (+2 comps); `src/main.cpp` `setContextProperty("History", …)` | REUSE `Panel`,`SegmentedTabs`,`SelectField`,`ToolbarButton`,`KVRow`, `LineChartItem`. ADD `StatTriple`,`CrosshairChart` |
| 11 | `…/11_Analizator_przestrzeni_dyskowej.png` | **24** / Hardware | REUSE `src/core/DiskCollector.{h,cpp}` (`devices`, rates), `df`/statvfs parsing; REUSE `App.fmtBytes` | `src/core/DiskUsageModel.{h,cpp}` (cancellable async walker), `src/qml/pages/StorageAnalyzerPage.qml`, `src/qml/components/TreemapView.qml`, `src/qml/components/FolderTable.qml`, `src/qml/components/BreadcrumbBar.qml` | `CMakeLists.txt:17-31` (+1 cpp), `:77-94` (+page), `:48-76` (+3 comps); `src/main.cpp` `setContextProperty("DiskUsage", …)` | REUSE `Panel`,`StatCard`,`Meter`,`SelectField`,`ToolbarButton`,`TableHead`, `ListView`+`reuseItems`, `Toast`. ADD `TreemapView`,`FolderTable`,`BreadcrumbBar` |
| 12 | `…/12_Diagnostyka_systemu.png` | **25** / System | REUSE `Monitor.sensors` (temps, uptime, process count), `Journal` (error counts), `Services`, `DiskCollector.devices`, `NetCollector`, `GpuCollector.nvmlFailed/nvmlError` | `src/core/DiagnosticsModel.{h,cpp}` (check runner on QtConcurrent, tri-state result), `src/core/CheckRegistry.{h,cpp}`, `src/qml/pages/DiagnosticsPage.qml`, `src/qml/components/CheckResultRow.qml`, `src/qml/components/DiagLogView.qml` | `CMakeLists.txt:17-31` (+2 cpp), `:77-94` (+page), `:48-76` (+2 comps); `src/main.cpp` `setContextProperty("Diagnostics", …)` | REUSE `Panel`,`Badge`,`StatusDot`,`ToolbarButton`,`KVRow`, `SectionTitle`, `Chip`. ADD `CheckResultRow`,`DiagLogView` |
| 13 | `02_Funkcje_premium/13_Mini_monitor_i_zasobnik.png` | Mini monitor **window** + tray / Floating | EXTEND `src/AppController.{h,cpp}` (tray menu items "Open / Pause monitoring / Quit" — `QSystemTrayIcon` already at `AppController.h:71`, `setupTray()` at `:64`); REUSE `Monitor.*` (shared singleton — no second sampler), `Settings.minimizeToTray` (`SettingsController.h:46`) | `src/qml/windows/MiniMonitorWindow.qml`, `src/core/MiniMonitorController.{h,cpp}` (window lifecycle + pause), `src/qml/components/CompactMeterRow.qml` | `CMakeLists.txt:17-31` (+1 cpp), `:45-95` QML list add `src/qml/windows/MiniMonitorWindow.qml` + new dir; `src/qml/Main.qml:120-140` `Component.onCompleted` to create it when `Settings.miniMonitorEnabled` | REUSE `MiniMeter`,`StatusDot`,`IconBadge`,`Theme`. ADD `CompactMeterRow` |
| 14 | `…/14_Personalizacja_pulpitu_i_eksport.png` | **27** / Preferences | EXTEND `src/qml/pages/DesktopPage.qml` (widgets become data-driven from a layout model instead of hardcoded `Repeater` at `:184`); REUSE `ResourceCard`,`SummaryCard`, `Monitor.*` | `src/qml/pages/LayoutEditorPage.qml`, `src/qml/components/DragGrid.qml`, `src/qml/components/WidgetCatalogRow.qml`, `src/qml/components/ExportDialog.qml`, `src/core/LayoutModel.{h,cpp}`, `src/core/ExportController.{h,cpp}` | `CMakeLists.txt:17-31` (+2 cpp), `:77-94` (+page), `:48-76` (+3 comps); `src/main.cpp` `setContextProperty("Layout", …)` | REUSE `Panel`,`SwitchPill`,`ToolbarButton`,`SelectField`,`FormDialog`,`ResourceCard`,`Toast`. ADD `DragGrid`,`WidgetCatalogRow`,`ExportDialog` |
| 15 | `…/15_Profile_i_integracje.png` | **26** / Gaming & media | EXTEND `src/core/GameMonitor.cpp` (Proton/Lutris detection); REUSE `GameSuiteModel` from row 01, `PowerProfileModel` from row 03, `PolkitRunner` from row 03 | `src/qml/pages/ProfilesPage.qml`, `src/qml/components/IntegrationCard.qml`, `src/core/ProfileEngine.{h,cpp}` (profile → PPD hold + gamemode + renice plan, with restore) | `CMakeLists.txt:17-31` (+1 cpp), `:77-94` (+page), `:48-76` (+1 comp) | REUSE `Panel`,`StatusDot`,`Badge`,`ToolbarButton`,`ProfileCard`(row 03),`ToggleRow`. ADD `IntegrationCard` |
| 16 | `…/16_Skroty_i_kopie_zapasowe.png` | **17** / Preferences | EXTEND `src/qml/pages/SettingsPage.qml` (now ~900 l. with `Monitoring`/`Notifications` section headers at `:455`, `:584` and one `SegmentedTabs` at `:489`, but still **no** 5-tab shell, no shortcut editor, no backup UI → add them); EXTEND `src/qml/Main.qml:161-186` (shortcuts become model-driven); EXTEND `src/core/SettingsController.{h,cpp}` (33 keys today → add §4.6/§5.8 keys) | `src/core/ShortcutModel.{h,cpp}`, `src/core/BackupController.{h,cpp}`, `src/qml/components/ShortcutRow.qml`, `src/qml/components/BackupRow.qml`, `src/qml/components/SettingsTabBar.qml` | `CMakeLists.txt:17-31` (+2 cpp), `:48-76` (+3 comps) | REUSE `ToggleRow`,`SwitchPill`,`SpinField`,`SelectField`,`AccentSwatch`,`ThemeThumb`,`SearchField`,`FormDialog`,`Toast`,`SectionTitle`,`Panel`. ADD `ShortcutRow`,`BackupRow`,`SettingsTabBar` |

---

## 3. Verified data-source inventory (this host, read-only commands actually run)

Host: Fedora 45 (KDE Plasma Desktop Edition), kernel `7.3.11-300.fc45.x86_64`, user `demo` uid 1000, groups `demo,wheel`, SELinux `Enforcing`, Wayland (`WAYLAND_DISPLAY=wayland-1`).

| Source | Real? | Command actually run | Result / consequence |
|---|---|---|---|
| `/proc/cpuinfo`, `/proc/loadavg`, `/proc/stat` | **YES** | `grep -m1 'model name' /proc/cpuinfo; nproc` | `AMD Ryzen 7 5800X 8-Core Processor`, 16 CPUs. `CpuCollector` already consumes these. |
| `/proc/meminfo` | **YES** | `head -3 /proc/meminfo` | `MemTotal 16276652 kB` (≈15.5 GiB). **Mockup 07 shows 48 GB and mockup 09 shows 8.9/15.5 — never hardcode.** |
| Swap | **YES** | `grep -E 'SwapTotal\|SwapFree' /proc/meminfo` | 8388604 kB total, 4721136 kB free. |
| `/proc/diskstats`, mounts | **YES** | `df -hT -x tmpfs -x devtmpfs` | btrfs `/` 952G (17%), `/boot` ext4, `/mnt/windows` fuseblk 238G, `/mnt/sata-1tb` 954G, `/mnt/hdd-500gb` 466G → 4 real block devices to list. |
| `/proc/net/dev` | **YES** | `cat /proc/net/dev` | `lo`, `enp42s0` (rx 6.76 GB), `wlo1` (**rx 0 bytes → Wi-Fi adapter present but not carrying traffic**). |
| `/sys/class/hwmon` chips | **YES (5 chips)** | `for h in /sys/class/hwmon/hwmon*; do cat $h/name; done` | `hwmon0 nvme`, `hwmon1 nvme`, `hwmon2 k10temp`, `hwmon3 r8169_0_2a00:00`, `hwmon4 mt7921_phy0`. `SensorsCollector.cpp:39-74` already walks exactly this. |
| CPU temperature | **YES** | `cat /sys/class/hwmon/hwmon2/temp1_input` (42750) + `sensors` | k10temp `Tctl 41.2 °C`, `Tccd1 40.5 °C`. |
| Per-core CPU temps | **NO** | `sensors` full output + `ls /sys/class/hwmon/hwmon2/temp*_input` | Only `temp1_input` (Tctl) and `temp3_input` exist. k10temp exposes **no per-core temps** → mockup 02 rows "CPU (average core)" and "CPU (highest core)" (Polish mockup labels „CPU (Średnia rdzeni)”, „CPU (Najwyższy rdzeń)”) are impossible. |
| NVMe temperatures | **YES** | `cat /sys/class/hwmon/hwmon0/temp1_input` (24850), `hwmon1/temp1..3_input` | Composite 24.9 °C / 31.9 °C, `temp1_max` 89.85 °C. |
| NIC / Wi-Fi temperatures | **YES** | `hwmon3/temp1_input` (31500), `hwmon4/temp1_input` (28000) | r8169 31.5 °C, mt7921 28.0 °C — real extra rows not in the mockup; `SensorsCollector.cpp:28-31` already classifies them. |
| **Fan RPM** | **NO** | `for f in /sys/class/hwmon/hwmon*/fan*_input; do …; done` → **zero files matched** | No `fan*_input` on any chip. Mockup 02 `920 RPM` card + fan chart + mockup 03 "Fans (CPU) 1200 RPM" (Polish mockup label `Wentylatory (CPU) 1200 RPM`) are unavailable. `SensorsCollector.cpp:61-65` correctly yields an empty `fans` list. |
| GPU fan | **PARTIAL (percent only)** | `nvidia-smi --query-gpu=fan.speed --format=csv` | `0 %` (fan-stop). Percent is real; RPM is not exposed by NVML. |
| Motherboard / chipset / VRM temps | **NO** | `sensors` full output | No `it87`/`nct677x`/`k10temp`-board sensor. Entire mockup 02 "Motherboard" group (system, chipset, VRM, "auxiliary sensor"; Polish mockup labels „Płyta główna”, „czujnik pomocniczy”) is unavailable. |
| GPU vendor / driver | **YES** | `lspci \| grep -i vga`; `lsmod \| grep nvidia`; `nvidia-smi --query-gpu=driver_version` | `NVIDIA GB206 [GeForce RTX 5060 Ti]`, driver **580.196.07**, modules `nvidia,nvidia_modeset,nvidia_drm,nvidia_uvm`. |
| **NVML** | **YES** | `ls -la /usr/lib64/libnvidia-ml.so*` → `libnvidia-ml.so.580.196.07` present; `GpuCollector.cpp:13-29` already `dlopen`s it | Utilization 9 %, temp 35 °C, VRAM 2125/16311 MiB, SM clock 1537 MHz, power.draw 22.95 W. |
| GPU memory/hotspot temp | **NO** | `nvidia-smi -q -d TEMPERATURE` | Only `GPU Target Temperature : N/A` + core temp. Mockup 02 rows "GPU (memory)" and "GPU (hotspot)" (Polish mockup labels „GPU (pamięć)”, „GPU (hotspot)”) unavailable. |
| GPU PCIe link | **YES** | `nvidia-smi --query-gpu=pcie.link.gen.current,pcie.link.width.current,pcie.link.gen.max,pcie.link.width.max` | `1, 8, 4, 16` → report both current (idle downclock) and max (Gen4 x16). Mockup 07 „PCIe 4.0 x16” is real. |
| GPU power limit + range | **YES (read)** | `nvidia-smi --query-gpu=power.limit,power.min_limit,power.max_limit,enforced.power.limit` | `180.00 W, 150.00 W, 180.00 W, 180.00 W`. **Writing** needs root → polkit. |
| **CPU package power (RAPL)** | **NO** | `cat /sys/devices/virtual/powercap/intel-rapl/intel-rapl:0/energy_uj` → `Brak dostępu` (Polish system message: "Access denied") | powercap dir exists (`package-0`) but `energy_uj` is root-only. `SensorsCollector.cpp:97-117` already returns `-1`. Mockup 03 `CPU 28 W` and `Łącznie 45 W` (Polish mockup label: "Total 45 W") unavailable. |
| k10temp power | **NO** | `ls /sys/class/hwmon/hwmon2/power*_average` → none | `SensorsCollector.cpp:111-115` fallback also empty. |
| Battery / UPS | **NO** | `ls /sys/class/power_supply/` (empty); `busctl get-property org.freedesktop.UPower … OnBattery` → `b false` | Desktop. Mockup 13 tray battery glyph must not be shown. |
| D-Bus `systemd1` (system) | **YES** | `busctl --system list`; `systemctl list-units --type=service --state=running` | 4+ running units listed; `ServiceModel` already uses this. |
| D-Bus `login1` | **YES** | `busctl call org.freedesktop.login1 /org/freedesktop/login1 org.freedesktop.login1.Manager ListUsers` | `a(uso) 1 1000 "demo" "/org/freedesktop/login1/user/_1000"` → 1 logged user. Underscore path form confirmed (matches project memory). |
| `journalctl` unprivileged | **YES** | `journalctl --no-pager -n 2` (rc 0), `journalctl -k -n 1` → kernel line returned, `journalctl --user -n 1` → discord line, `journalctl --disk-usage` → 284.5M | System **and** kernel entries readable because user is in `wheel` (10(wheel)) and `/var/log/journal/106407c0…` exists. **Must still degrade**: membership is host-specific. |
| `rpm -qa` | **YES** | `rpm -qa \| wc -l` | **2817** packages. |
| `dnf` security updates | **YES** | `dnf advisory summary` → `Security : 0`; `dnf advisory list --security` runs | **dnf5 syntax**: `dnf updateinfo list security` and `dnf -q --security check-update` both **fail** on this host. Use `dnf advisory …`. |
| `flatpak` | **YES** | `flatpak list --app --columns=name,version,size,installation` | 2 user apps: Heroic 621,9 MB, Prism Launcher 88,1 MB. |
| `ss` | **YES** | `ss -tunap`, `ss -tulnp` | established=73, listen=13, `users:(("brave",pid=4522,fd=62))` present. |
| Rootless PID→socket | **YES via `ss`** / **NO via `/proc/*/fd`** | `ls /proc/961/fd` → `Brak dostępu` (Polish system message: "Access denied"); `head -2 /proc/net/tcp` → 174 rows incl. `uid 1000` + `inode` | Ship `ss -tunap` as primary; fallback = join `/proc/net/{tcp,udp,tcp6,udp6}` inodes to `/proc/<own pid>/fd` symlinks. Other users' sockets show protocol/address but **no process name** → render `—` + uid, never guess. |
| **DMI without root** | **YES** | `cat /sys/class/dmi/id/{board_name,board_vendor,bios_version,product_name,sys_vendor}` → all readable, mode `-r--r--r--` | `MAG B550 TOMAHAWK MAX WIFI (MS-7C91)`, `Micro-Star International Co., Ltd.`, BIOS `2.C2`. **`/sys/firmware/dmi/id` does NOT exist on this kernel** — the existing `AppController.cpp:196` path `/sys/class/dmi/id/` is the correct one. |
| DMI CPU socket | **NO** | `cat /sys/devices/virtual/dmi/id/board_asset_tag` → `To be filled by O.E.M.`; `dmidecode -t processor` → `Permission denied` | Mockup 07 "CPU socket: AM4" (Polish mockup label „Gniazdo procesora: AM4”) unavailable. |
| RAM DIMM details | **NO** | `dmidecode` → `Permission denied`; `ls /sys/devices/system/edac/mc/` → no `mc*` | Mockup 07 "Configuration 2×24 GB / DDR4 / 3200 MHz / Dual Channel" (Polish mockup label „Konfiguracja 2×24 GB / DDR4 / 3200 MHz / Dual Channel”) unavailable. |
| `smartctl` | **NO (unprivileged)** | `smartctl -H /dev/nvme0n1` and `/dev/sda` → `Permission denied` | Do **not** build disk health on smartctl. |
| **UDisks2 SMART** | **YES** | `busctl introspect org.freedesktop.UDisks2 /org/freedesktop/UDisks2/drives/<drive-id>` | `SmartCriticalWarning` (empty), `SmartPowerOnHours 7943`, `SmartSelftestStatus "success"`, `SmartTemperature 306`, `SmartUpdated 1798362005`. NVMe drive object `SAMSUNG_MZFLV256HCHP…` exposes the same set (`3583 h`, selftest `""`). **This is the real disk-health source** for mockups 11/12. |
| power-profiles-daemon | **YES (via tuned-ppd)** | `busctl --system list \| grep PowerProfiles` → `org.freedesktop.UPower.PowerProfiles :1.24 tuned-ppd`; `… ActiveProfile` → `"power-saver"`; `… Profiles` → `power-saver, balanced, performance` | **tuned-ppd exposes no writable `Profile` property** (`get-property … Profile` → `No such property`). Switching = `HoldProfile(sss)` / `ReleaseProfile(u)`. Mockup 03/15 profile cards map 1:1 to these three. |
| `gamemoded` | **YES** | `which gamemoded gamemoderun` → both present; `busctl --user list` → `com.feralinteractive.GameMode (activatable)`; `systemctl --user status gamemoded` → `○ inactive`; `busctl --user call … QueryStatus` → `expecting 'i'` | Real on/off state; `QueryStatus(pid)` takes a PID. No profile concept (D3). |
| MangoHud config/logs | **INSTALLED, NO OUTPUT** | `rpm -q mangohud` → `mangohud-0.8.3~rc1-4.fc45`; `ls ~/.config/MangoHud/` → absent; `ls /tmp/mangohud*` → absent | Overlay **status** is detectable only from a running game's cmdline; **FPS/frametime/1% low have no source today**. Writing `~/.config/MangoHud/*.conf` is real and reversible. |
| Steam / Proton / Lutris | **YES** | `ls ~/.steam/steam/steamapps/appmanifest_*.acf \| wc -l` → **9**; `ls ~/.local/share/Steam/steamapps/common` → `God of War Ragnarok`, `Spyro Reignited Trilogy`, `Proton - Experimental`, …; `which lutris` → `/usr/bin/lutris`, `~/.local/share/lutris` exists | Installed-game list is parseable from `.acf`. `libraryfolders.vdf` has no `appid` lines on this Steam version → parse `.acf`, not the vdf. |
| OBS | **YES** | `rpm -qf /usr/bin/obs` → `obs-studio-32.2.2-3.fc45.x86_64` | Mockup 15's "OBS: Not detected" + "Install" button (Polish mockup labels `OBS: Nie wykryto`, `Zainstaluj`) is **wrong for this host** — detection must drive the button. |
| Dolphin | **YES** | `which dolphin`; `rpm -q dolphin` → `dolphin-26.12.0-1.fc45` | Enables "Open folder (read-only view)" in mockup 11. |
| polkit / pkexec | **YES** | `which pkexec`; `systemctl is-active polkit` → `active`; `pkaction \| wc -l` → 286 | Available; user is in `wheel`, so an agent prompt will succeed interactively. |
| KDE notification daemon | **YES** | `busctl --user list \| grep -i Notification` → `org.freedesktop.Notifications` owned by `plasmashell` | `Notifier` works; no portal fallback needed. |
| **Qt6 Sql + QSQLITE** | **YES — verified by compiling and running** | `find_package(Qt6 REQUIRED COMPONENTS Core Sql)` succeeded; ran a probe in `/tmp/mtm-probe` against the real driver: `drivers=QSQLITE,QMARIADB,QMYSQL,QPSQL,QIBASE,QODBC`, `create=1`, `insert err=-`, `rows=1`, `journal_mode=delete` | **History store = SQLite via `Qt6::Sql` / `QSQLITE`.** Evidence: `/usr/lib64/cmake/Qt6Sql/Qt6SqlConfig.cmake` + `/usr/lib64/qt6/plugins/sqldrivers/libqsqlite.so` both present. (`rpm -q qt6-qtbase-sqlite` says "not installed" — the driver ships inside `qt6-qtbase`; the runtime test is authoritative.) |
| **KDE StatusNotifierItem host** | **YES** | `busctl --user list` → `org.kde.StatusNotifierWatcher` (`kded6`, pid 2803), `org.kde.StatusNotifierHost-2821` (`plasmashell`); `ls /usr/lib64/qt6/plugins/platformthemes/` → `KDEPlasmaPlatformTheme6.so` | `QSystemTrayIcon` (already in `AppController.h:71`) has a live SNI host → mockup 13 tray menu is real. |
| Global shortcuts | **PARTIAL** | `busctl --user list` → `org.kde.kglobalaccel` (`kwin_wayland`) | No supported third-party registration API → D7. |
| Disk-analyzer scan cost | **MEASURED** | `/usr/bin/time du -sx $HOME` → a few hundred GB, completed under the 25 s timeout; `du -sx Documents Pobrane` → 0.02 s | A full-home walk is seconds, not minutes, but must still be chunked/cancellable (§4.4). |
| **1920×1080 / 2560×1440 / 3440×1440 acceptance** | **TESTABLE** | `kscreen-doctor -o` → output `DP-3`, current `3440x1440@99.98*`, modes include `2560x1440@165.00` and `1920x1080@165.00`; `Scale: 1`; a second output at `1920x1080@240.00*` is present | Test recipe (non-destructive, restores state): `kscreen-doctor output.DP-3.mode.1920x1080@60` → run `MTM_W=1920 MTM_H=1080 ./build/mrbrodacz-taskmanager` → `MTM_SHOT=/tmp/shot.png MTM_SHOT_PAGE=<n>` → restore `kscreen-doctor output.DP-3.mode.3440x1440@99.98`. `MTM_W/MTM_H/MTM_SHOT/MTM_SHOT_PAGE` hooks already exist (`src/qml/Main.qml:12-13`, `:143-158`). Additionally `QT_SCALE_FACTOR` is unset and `Settings.uiScale` is bounded `qBound(75, v, 200)` (`SettingsController.cpp:205-206`) → cover HiDPI without touching the compositor. |

---

## 4. Unavailable-data register (anti-fabrication contract)

Every row = a mockup widget with **no real source on this host**. Implementation must render the exact fallback
state, never a placeholder number. PL strings follow `i18n/mrbrodacz-taskmanager_pl.ts` conventions
(`<context>` = file/class name, English `<source>`, Polish `<translation>`; existing precedents — Polish catalog
entries kept as-is because they are the translations: `Niedostępne` line 1890, `Brak danych` line 2087,
`Brak danych karty graficznej` line 978).

Mockup widget names in column 2 are the Polish labels drawn in the design PNGs, given here with an English gloss;
the `translation` (PL) column holds the literal Polish catalog text and stays untranslated by design.

Shared component: **`UnavailableNotice.qml`** (ADD) — icon + localized reason + optional "how to enable" line;
`Meter.qml:7` already renders values `< 0` as "no data", and `SensorsCollector`/`GpuCollector` already use `-1`
as the absent sentinel. Keep that convention everywhere.

| # | Mockup widget | Reason (verified) | Fallback `source` (EN) | `translation` (PL) |
|---|---|---|---|---|
| 1 | 01 FPS `120 FPS` | No MangoHud stats output exists | `"No FPS source"` | `"Brak źródła FPS"` |
| 2 | 01 FPS sparkline | same | `"FPS appears when a game runs with the MangoHud overlay"` | `"FPS pojawi się, gdy gra działa z nakładką MangoHud"` |
| 3 | 01 Frametime `8,3 ms` | same | `"No frametime source"` | `"Brak źródła czasu klatki"` |
| 4 | 01 Frametime chart | same | `"Enable MangoHud logging to collect frametimes"` | `"Włącz logowanie MangoHud, aby zbierać czasy klatek"` |
| 5 | 01 1% low `96 FPS` | Needs a frame-time series first | `"1% low requires frametime history"` | `"1% low wymaga historii czasu klatki"` |
| 6 | 01 GameMode "Profile: Performance (gaming)" (mockup label `Profil: Wydajność (gry)`) | GameMode has no profiles (D3) | `"Game Mode has no profiles — on/off only"` | `"Game Mode nie ma profili — tylko włącz/wyłącz"` |
| 7 | 01 MangoHud "Active" (mockup label `Aktywny`) | Not running now | `"Not detected in running games"` | `"Niewykryte w uruchomionych grach"` |
| 8 | 02 "Fans 920 RPM" card (mockup label `Wentylatory 920 RPM`) | No `fan*_input` on any hwmon chip | `"No fan sensor is exposed"` | `"Brak udostępnionego czujnika obrotów"` |
| 9 | 02 "Fan speed" chart (mockup label „Prędkość wentylatorów”) | same | `"Fan speed history unavailable on this board"` | `"Historia obrotów niedostępna na tej płycie"` |
| 10 | 02 row "CPU (average core)" (mockup label `CPU (Średnia rdzeni)`) | k10temp exposes only Tctl/Tdie | `"Per-core temperature not exposed"` | `"Temperatura poszczególnych rdzeni nieudostępniana"` |
| 11 | 02 row "CPU (highest core)" (mockup label `CPU (Najwyższy rdzeń)`) | same | `"Per-core temperature not exposed"` | `"Temperatura poszczególnych rdzeni nieudostępniana"` |
| 12 | 02 row "GPU (memory)" (mockup label `GPU (pamięć)`) | NVML reports core temp only | `"GPU memory temperature not exposed"` | `"Temperatura pamięci GPU nieudostępniana"` |
| 13 | 02 row "GPU (hotspot)" (mockup label `GPU (hotspot)`) | NVML reports core temp only | `"GPU hotspot temperature not exposed"` | `"Temperatura hotspot GPU nieudostępniana"` |
| 14 | 02 group "Motherboard" (system, chipset, VRM, auxiliary; mockup label `Płyta główna`, `pomocniczy`) | No super-I/O hwmon chip | `"No motherboard sensor driver is loaded"` | `"Brak sterownika czujników płyty głównej"` |
| 15 | 02 `Min./Maks.` columns ("Min./Max.") | No pre-launch history | `"Since app start"` | `"Od uruchomienia aplikacji"` |
| 16 | 03 `CPU 28 W` card | `powercap/energy_uj` is root-only; k10temp has no power | `"CPU power draw is not readable without root"` | `"Pobór prądu CPU nie jest odczytywalny bez uprawnień roota"` |
| 17 | 03 "Total (sensor estimate) 45 W" (mockup label `Łącznie (szacunek z czujników) 45 W`) | D2 — sum is forbidden | `"GPU power (NVML)"` (relabelled card) | `"Moc GPU (NVML)"` |
| 18 | 03 CPU line in "Energy usage history" (mockup label „Historia zużycia energii”) | same as 16 | `"CPU power series unavailable"` | `"Seria mocy CPU niedostępna"` |
| 19 | 03 row "Fans (CPU)" (mockup label `Wentylatory (CPU)`) | no fan sensor | `"No fan sensor is exposed"` | `"Brak udostępnionego czujnika obrotów"` |
| 20 | 03 "CPU power limit" selector (mockup label `Limit mocy CPU`) | AMD pstate limit needs root, no D-Bus API | `"Not supported (no driver access)"` | `"Niedostępny (brak wsparcia sterownika)"` |
| 21 | 03 "Combined power limit" (mockup label `Limit mocy łączniej`; the mockup's own spelling) | mockup itself shows it greyed | `"Not supported (no driver access)"` | `"Niedostępny (brak wsparcia sterownika)"` |
| 22 | 07 "Graphics card → Memory type (GDDR7)" (mockup labels `Karta graficzna`, `Typ pamięci (GDDR7)`) | NVML v1 ABI exposes no memory type | `"Memory type not reported by the driver"` | `"Typ pamięci nie zgłaszany przez sterownik"` |
| 23 | 07 "Bus (128-bit)" (mockup label `Magistrala (128-bit)`) | no source | `"Bus width not reported by the driver"` | `"Szerokość magistrali nie zgłaszana przez sterownik"` |
| 24 | 07 "Motherboard → CPU socket (AM4)" (mockup labels `Płyta główna`, `Gniazdo procesora (AM4)`) | DMI socket field empty/root-only | `"Socket not reported by firmware"` | `"Gniazdo nie zgłoszone przez firmware"` |
| 25 | 07 "RAM memory → Configuration (2 × 24 GB)" (mockup label `Pamięć RAM → Konfiguracja (2 × 24 GB)`) | dmidecode root-only | `"Module layout needs root access"` | `"Układ modułów wymaga uprawnień roota"` |
| 26 | 07 "RAM → Type (DDR4)" (mockup label `RAM → Typ (DDR4)`) | same | `"Module layout needs root access"` | `"Układ modułów wymaga uprawnień roota"` |
| 27 | 07 "RAM → Clock (3200 MHz)" (mockup label `RAM → Taktowanie (3200 MHz)`) | same | `"Module layout needs root access"` | `"Układ modułów wymaga uprawnień roota"` |
| 28 | 07 "RAM → Mode (Dual Channel)" (mockup label `RAM → Tryb (Dual Channel)`) | same | `"Module layout needs root access"` | `"Układ modułów wymaga uprawnień roota"` |
| 29 | 07 "Processor → Base clock" (mockup label `Procesor → Taktowanie bazowe`) | no `base_frequency` under amd-pstate | `"Base clock not reported"` | `"Taktowanie bazowe nie zgłoszone"` |
| 30 | 08 "Traffic (connection)" per-connection chart (mockup label `Ruch (połączenie)`) | `ss`/`/proc/net/tcp` carry no per-connection byte counters | `"Per-connection throughput is not measurable"` | `"Przepustowość na połączenie nie jest mierzalna"` |
| 31 | 08 process column for other users' sockets | `/proc/<pid>/fd` denied | `"Hidden (other user)"` | `"Ukryty (inny użytkownik)"` |
| 32 | 09 "Description" column (process description; mockup label `Opis`) | no catalog on the system | `"No description available"` | `"Brak opisu"` |
| 33 | 12 "RAM memory → OK" check (mockup label `Pamięć RAM → OK`) | no unprivileged memory test | `"Not checked"` | `"Nie sprawdzono"` |
| 34 | 15 "OBS → Install" button (mockup label `OBS → Zainstaluj`) | OBS **is** installed (32.2.2) | button replaced by `Start` / `Detected` (catalog EN sources; Polish `Uruchom` / `Wykryto`) | `"Uruchom"` / `"Wykryto"` |
| 35 | 16 global system-wide shortcut capture | no third-party KGlobalAccel API (D7) | `"System-wide shortcuts are managed in KDE System Settings"` | `"Skróty systemowe zarządzane są w Ustawieniach KDE"` |
| 36 | 13 tray battery glyph | `/sys/class/power_supply` empty | omit the item entirely | *(no string — hidden)* |

**Count of mockup widgets with no real data source on this machine: 36** (rows 1–36; row 34 and 36 are
"remove/hide", rows 15 and 20–21 are relabel/already-greyed in the mockup).

Additional **conditional** unavailables that must be implemented as runtime checks, not constants (they work on
this host but are not guaranteed elsewhere): `journalctl` access (depends on `wheel` membership), NVML (driver
absent / Flatpak sandbox — already handled via `GpuCollector::nvmlFailed`), `dnf advisory` (offline metadata),
UDisks2 SMART (`SmartSelftestStatus ""` on the NVMe → must show "Not checked", i.e. catalog source `Not checked` / Polish `Nie sprawdzono`, not OK).

---

## 5. Architecture decisions

### 5.1 Backend layering (what wraps what)

```
QML pages
   └── context properties (main.cpp:80-86)
        App | Settings | Monitor | Autostart | Services | Journal | Alerts   [existing]
        + Power | Security | Packages | Machine | Connections | DiskUsage |
          History | Layout | Diagnostics | GameSuite                         [new]
              │
SystemMonitor (existing, unchanged ownership model)
  cpu_ mem_ disk_ net_ sensors_ gpu_ processes_ game_ users_      SystemMonitor.cpp:19-28
              │
  ┌───────────┴────────────────────────────────────────────────────────┐
  │ /proc + /sys fast path   │ D-Bus path          │ process-spawn path │
  │ Cpu/Mem/Disk/Net/Sensors │ UserSessionModel,   │ PackageModel (rpm,  │
  │ GpuCollector (NVML)      │ ServiceModel,       │ dnf advisory,      │
  │                          │ PowerProfileModel,  │ flatpak, ss)       │
  │                          │ GameMode, UDisks2   │                    │
  └──────────────────────────┴─────────────────────┴────────────────────┘
                     HistoryStore (QtSql) ← single writer, fed by Monitor::ticked
```

* New models **must not** re-read `/proc`/`/sys` that an existing collector already owns. `PowerProfileModel`
  reads GPU power from `GpuCollector::powerWatts()` (`GpuCollector.h:27,68`), never by shelling out to
  `nvidia-smi`. `DiagnosticsModel` reads `Monitor.sensors`, `Monitor.gpu.nvmlFailed`, `Journal` counts —
  it is an aggregator, not a second sampler.
* `GameSuiteModel` owns Steam/Proton/Lutris/MangoHud/OBS concerns and **delegates process detection to
  `GameMonitor`** (`GameMonitor.h:12-16`) rather than duplicating the `/proc` cmdline walk.
* `HistoryStore` is the only component that touches the DB. Pages read through `HistoryQueryModel`
  (a `QAbstractListModel` over prepared statements), never by executing SQL from QML.

### 5.2 Worker-thread pattern (copy this, exactly)

The repo's established async pattern is `QtConcurrent::run` + a `QFutureWatcher` member, with the model object
staying on the GUI thread:

* `src/core/ProcessModel.h:11` — `template <class T> class QFutureWatcher;`
* `src/core/ProcessModel.h:90` — comment: *"Heavy /proc work runs on a QtConcurrent thread; the model itself stays…"*
* `src/core/ProcessModel.cpp:116-123` — watcher created in the model, `finished` lambda applies the result,
  `scanWatcher_->setFuture(QtConcurrent::run(&ProcessModel::scan, prevRows_, prevTotalTicks_, …))`
* `src/core/ProcessModel.cpp:127` — *"Runs on a QtConcurrent thread — only local/copied state may be touched."*
* `src/core/SystemMonitor.cpp:16-18` — collectors deliberately stay on the GUI thread because QML binds to their
  NOTIFY signals.

Rules for every new long task (`PackageModel::refresh`, `ConnectionModel::refresh`, `DiskUsageModel::scan`,
`DiagnosticsModel::run`, `HistoryStore::flush`, `BackupController::create`, `ExportController::run`):

1. Free function / static method returns a plain value or `QVector<Struct>`; **touches no `QObject` member and
   emits no signal** (mirror `ProcessModel::scan`).
2. `QFutureWatcher<T>` child of the model; `connect(w, &QFutureWatcher<T>::finished, this, [this]{ … })`.
3. Never block the GUI thread on `QProcess::waitForFinished()` — use `QProcess` signals, or run the process
   inside the concurrent function.
4. Re-entrancy guard: skip a tick if the previous future is still running (`watcher_->isRunning()`), so a slow
   `dnf advisory` cannot pile up workers.
5. Cancellation: `DiskUsageModel` and `DiagnosticsModel` expose `cancel()` backed by an
   `std::atomic<bool>` captured by value into the running function.

### 5.3 Cache + interval throttling per data class

`SystemMonitor::onTick` (`SystemMonitor.cpp:90-106`) is the 1 s heartbeat. New classes follow the existing
"every N ticks" idiom at `SystemMonitor.cpp:101-103` (`if (++tickCount_ % 5 == 1) users_->refresh();`).

| Data class | Class | Min interval | Extra rule |
|---|---|---|---|
| CPU/RAM/VRAM/GPU util, net rates, disk IO | A live | `Settings.refreshMs` (250–10 000 ms, `SystemMonitor.cpp:34`) | ≥ 2000 ms floor when `Settings.lowResourceMode` (`main.cpp:66-67`) |
| hwmon temps, NVML temp/power/fan | B slow-temp | 2 s (every 2nd tick) | value cached; re-read only on tick |
| logind users/sessions, systemd units | C dbus | 5 s (every 5th tick) | already the rule for `users_` |
| UDisks2 SMART | D health | 60 s + explicit refresh button | `SmartUpdated` gate: skip if unchanged |
| `rpm -qa`, `flatpak list` | E inventory | 10 min + manual "Check updates" (catalog source `Check updates`) | result cached to disk; page renders cache immediately, then updates |
| `dnf advisory` | F network | 60 min + manual only | never on a timer at start-up; show last-check timestamp |
| `ss -tunap` | G sockets | 3 s | pause entirely when page not visible |
| Directory-size walk | H one-shot | on demand only | incremental, cancellable, ≤ 40 ms CPU slice per batch, 100 ms sleep between batches |
| MangoHud stats tail | I file tail | 1 s while a game runs | `QFileSystemWatcher`, stop when no game |
| History DB write | J batch | 1 write / 5 s, batched | single transaction per flush, never per tick |

### 5.4 Off-screen chart suppression (currently missing — must be added)

`LineChartItem::setSeries` (`src/ui/LineChartItem.cpp:44-50`) and `setSeries2` (`:52-58`) unconditionally start
`animTimer_` (`:47`, `:55`) and call `update()` (`:48`, `:56`); there is **no visibility gate anywhere in that
file** (grep for `visible|windowVisible|exposed` returns only `animTimer_.isActive()` checks). With ~30 chart
instances this is the single largest CPU risk in the expansion.

Fix in the foundation stage, inside `LineChartItem`:
* gate `update()` and `animTimer_.start()` on `isVisible()` && `window() && window()->isVisible()` &&
  `!window()->isMinimized()`;
* connect to `QQuickItem::visibleChanged` and `windowChange` to restart/stop the animation timer;
* when suppressed, `setSeries` stores the target list and adopts it without animating on the next reveal.

QML-side complement: `Main.qml:80-87` already keeps inactive pages `visible: false` via the `Loader`, so the
C++ gate is sufficient for hidden pages. Add the same gate to `SummaryCard`/`ResourceCard`/`MiniMeter` sparkline
bindings so a hidden page does not even re-evaluate the series binding.

### 5.5 Long-table virtualization (existing idiom, mandatory for new tables)

Only 4 of 18 pages use `ListView` today (`AutostartPage`, `JournalPage`, `ProcessesPage`, `ServicesPage`) and
only one sets `reuseItems: true` (`src/qml/pages/ProcessesPage.qml:352`). Every new table page — Apps (2817 RPM
rows), Connections (73+ sockets), Sensor table, Disk-analyzer folder table, Diagnostics checks, User processes —
must use:

```qml
ListView {
    model: SortFilterProxyModel or the C++ view_ index list   // ServiceModel.h:105 pattern
    reuseItems: true
    boundsBehavior: Flickable.StopAtBounds
    cacheBuffer: 600
    ScrollBar.vertical: QQC.ScrollBar {}
}
```

Sort/filter stays in C++ using the existing `view_` index-array pattern (`src/core/ServiceModel.h:104-105`)
rather than QML `SortFilterProxyModel`, which is the type that broke under Qt 6.10/6.12 (project memory:
`Sorter`/`RoleSorter` moved to `QtQml.Models`). **Do not introduce QML Sorter types into new pages.**

### 5.6 History persistence — **decision: SQLite via `Qt6::Sql` / `QSQLITE`**

Chosen because the driver was proven to open, create, insert and select at runtime on this exact host (§3).
JSONL is rejected: mockup 10 needs 1 h/24 h/7 d range queries with average/max/min aggregation, which is a
`SELECT` with `GROUP BY` on a bucket, not a file scan.

* Path: `~/.local/share/MrBrodacz/TaskManager/history.db`
  (same identity as the existing INI at `~/.config/MrBrodacz/TaskManager.ini`, `src/main.cpp:23` and
  `SettingsController.cpp:33`). Create the dir with `QDir::mkpath`; if the DB cannot be opened, **disable
  persistence and show a "Local history: disabled" notice** rather than crashing.
* Schema (single sample table + rollups):
  ```sql
  CREATE TABLE sample(
    ts INTEGER NOT NULL,               -- epoch ms, UTC
    cpu REAL, mem REAL, swap REAL, gpu REAL, vram REAL,
    net_rx REAL, net_tx REAL, disk_read REAL, disk_write REAL,
    cpu_temp REAL, gpu_temp REAL, gpu_watt REAL,
    PRIMARY KEY(ts));
  CREATE INDEX ix_sample_ts ON sample(ts);
  CREATE TABLE rollup(bucket INTEGER PRIMARY KEY,       -- epoch seconds / 60
    cpu_avg REAL, cpu_max REAL, cpu_min REAL,
    mem_avg REAL, mem_max REAL, mem_min REAL,
    gpu_avg REAL, gpu_max REAL, gpu_min REAL,
    net_avg REAL, net_max REAL, net_min REAL,
    rows INTEGER);
  CREATE TABLE meta(key TEXT PRIMARY KEY, value TEXT);  -- schema_version, last_flush
  ```
  `NULL` = "not available", **never** `0`. This is what keeps rows 16/18 of the register from becoming fake zeros.
* Sampling: one row per 5 s (not per tick) written in a single transaction.
* Retention: `1h` raw · `24h` 1-minute rollup · `7d` 10-minute rollup. A `PRUNE` pass runs on flush:
  raw older than 1 h is aggregated then deleted; rollups older than 7 d are deleted.
* Size cap: `Settings.historyMaxMb` (default 200, range 20–2048). Enforced with
  `PRAGMA page_size * PRAGMA page_count` after each flush; on overflow, tighten retention oldest-first and
  log one `qInfo` line. `PRAGMA journal_mode=DELETE` (observed default) and `synchronous=NORMAL` to keep the
  write cheap.
* Gap honesty: the page must render **only the rows that exist**. When the app was closed, show a
  `Przerwa w danych` marker, not a flat interpolated line — the store only has data while the app runs.
* Migration: existing `SettingsController::historySnapshot()` / `storeHistorySnapshot()`
  (`SettingsController.cpp:213-229`, called from `main.cpp:70` and `main.cpp:139`) stays as-is for the
  ≤600 s live-ring warm start; `HistoryStore` is additive and does not replace it.

### 5.7 Polkit design for privileged operations

One helper, `src/core/PolkitRunner.{h,cpp}`, wrapping `/usr/bin/pkexec <exact binary> <fixed args…>` via
`QProcess`. **No shell string interpolation of user input** (args are a `QStringList`, validated against a
per-action allow-list). It returns a human-readable error string on failure, matching the repo convention
(`ProcessModel::terminate` returns `QString`, `ProcessModel.h:68`).

| Operation | Privileged command (allow-listed) | Scope | Restore requirement |
|---|---|---|---|
| GPU power limit | `nvidia-smi -pl <N>` | **one GPU, one integer**, validated against the live `power.min_limit`/`max_limit` (150–180 W here) | **MANDATORY**: store the pre-change `enforced.power.limit` in `Settings.gpuPowerOriginal`, re-read it immediately after applying, and offer "Restore default" (catalog source `Restore default`) on the same card. On app exit with an un-restored limit, show a confirmation dialog and write a `pending_restore` flag checked at next start. |
| System package update / remove | `dnf upgrade --security <names>` / `dnf remove <names>` | exact package names only | n/a |
| Package remove confirmation | — | **must first run a reverse-dependency check** (`dnf repoquery --whatrequires`) and display the dependent count; abort if the list is non-empty unless the user explicitly accepts | n/a |
| Enable/disable firewalld / SELinux | **NOT OFFERED** | — | Owner rule: no automatic disabling of security protections. The page reports state and links to the official tool only. |
| `smartctl` deep test | **NOT OFFERED** (root-only, §3) | — | Use UDisks2 `SmartUpdate`/`SmartSelftestStart`, which are polkit-gated by udisks2 itself. |
| Renice other users' processes | **NOT OFFERED** | — | `ProcessModel::setPriority` (`ProcessModel.h:69`) stays limited to own PIDs. |

The app itself never runs as root and never calls `setuid`. If no polkit agent responds, the operation must
return the existing-style readable error (`docs/BUILDING.md` §7 already states this expectation).

### 5.8 Settings keys for the new pages (Settings stays the single source)

All new keys go through the `SettingsController` macro setters (`SettingsController.cpp:119-180`) so the
the Advanced tab (Polish UI label `Zaawansowane`) is the only editor. Prefixes group them:

```
power.profileEnabled            bool     power.gpuLimitEnabled      bool
power.activeProfile             str      power.gpuLimitWatt         int
power.gpuPowerOriginal          int      power.pendingRestore       bool
history.enabled                 bool     history.retentionHours     int   (1 | 24 | 168)
history.sampleSeconds           int      history.maxMb              int
history.exportDir               str
security.refreshMinutes         int      security.showOtherUsers    bool
packages.refreshHours           int      packages.showFlatpak       bool
connections.refreshSeconds      int      connections.hideLoopback   bool
diagnostics.autoRunOnStart      bool     diagnostics.lastRunEpoch   int
diskusage.scanRoot              str      diskusage.maxDepth         int
games.mangohudPreset            str      games.autoDetectSteam      bool
games.mangohudLogging           bool     profiles.active            str
profiles.autoSwitchOnGame       bool     layout.desktopWidgets      var
layout.editMode                 bool     layout.savedAt             int
miniMonitor.enabled             bool     miniMonitor.opacity        real
miniMonitor.position            str      miniMonitor.items          var
backup.enabled                  bool     backup.frequencyHours      int
backup.keepCount                int      backup.dir                 str
backup.lastEpoch                int      shortcuts.overrides        var
```

### 5.9 Known defect to fix in the foundation stage (blocks 30-page navigation)

`src/qml/Main.qml:72-76` tracks loaded pages with an integer bitmask (`property int seenMask` /
`seenMask |= (1 << i)`), and `src/qml/Main.qml:82` tests it with `(pages.seenMask & (1 << index)) !== 0`.
JS bitwise ops are **32-bit signed**: at 18 pages today this is safe, but the plan reaches 29 pages (indices
0–28) and any page at index ≥ 31 would silently evaluate negative. Replace `seenMask` with a `bool[]` or a
`Set<int>` as part of the foundation refactor, and add the new pages to the three parallel lists
(`pageNames` `Main.qml:20-26`, `pageSources` `:90-96`, `Component` block `:98-115`) plus `Sidebar.navItems`
(`Sidebar.qml:29-51`).

`Sidebar.qml` also needs real group support: `navItems` has exactly one group with a single
`perfOpen` boolean (`Sidebar.qml:13`, `:55`, `:146-149`), and the live footer is a fixed `ColumnLayout`
(`:196-267`) outside the scrolling `ListView` (`:100`). For 7 groups × ~30 entries the model must become
`[{group, openKey, items:[…]}]` with a per-group open map, the whole rail (including the footer) inside the
`ListView`, and `contentItem`/`boundsBehavior` kept as-is so it can never overflow.

---

## 6. Ordered file-level change list (5 stages)

Build command after **every** stage (from `docs/BUILDING.md` §2; `build/` is already configured with Ninja):

```bash
cd ~/src/task-manager && cmake --build build -j$(nproc) && ctest --test-dir build --output-on-failure && MTM_SMOKE_PAGES=1 QT_QPA_PLATFORM=offscreen timeout 25 ./build/mrbrodacz-taskmanager
```

The smoke run must exit 0 with **no** `qrc:/qt/qml/... : qqmlcomponent: failed to create` line — that is the
green-build gate for every stage below.

### Stage 1 — `foundation` (grouped sidebar + shared UI kit + shared backend + history store)

| Order | File | Action |
|---|---|---|
| 1 | `src/core/HistoryStore.{h,cpp}` | CREATE — QtSql, §5.6 schema, prune, size cap |
| 2 | `src/core/HistoryQueryModel.{h,cpp}` | CREATE — list model over bucketed `SELECT` |
| 3 | `src/core/PolkitRunner.{h,cpp}` | CREATE — §5.7 |
| 4 | `src/core/UnavailableNotice` → `src/qml/components/UnavailableNotice.qml` | CREATE — §4 shared fallback |
| 5 | `src/qml/components/DataTable.qml` | CREATE — `ListView` + `reuseItems` + `TableHead` wrapper (§5.5) |
| 6 | `src/qml/components/SectionPageShell.qml` | CREATE — PageHeader + refresh `RangePicker` + `SearchField` scaffold used by every new page |
| 7 | `src/qml/components/NavGroup.qml` | CREATE |
| 8 | `src/ui/LineChartItem.cpp` / `.h` | EDIT — visibility gate (§5.4) |
| 9 | `src/qml/components/Sidebar.qml` | EDIT — grouped model, per-group open state, footer inside the list (§5.9) |
| 10 | `src/qml/Main.qml` | EDIT — `seenMask`→array, 7-group `pageNames`, new `Component`s, `Ctrl+Alt+9` and `Alt+1..0` remap to the grouped order |
| 11 | `src/core/SettingsController.{h,cpp}` | EDIT — add §5.8 keys (defaults only; no UI yet) |
| 12 | `src/core/SystemMonitor.{h,cpp}` | EDIT — own `HistoryStore`, subscribe to `ticked`, add `power_`/`history_` accessors |
| 13 | `src/main.cpp` | EDIT — `setContextProperty("History", …)` |
| 14 | `CMakeLists.txt` | EDIT — `find_package(... Sql)` `:7`, `Qt6::Sql` `:37`, new `.cpp` `:31`, new QML `:74`/`:94` |
| 15 | `tests/tst_historystore.cpp`, `tests/CMakeLists.txt` | CREATE/EDIT — schema, NULL-vs-0, prune, size cap |
| 16 | `i18n/mrbrodacz-taskmanager_pl.ts` | EDIT — new contexts + §4 strings |

**Acceptance:** app starts, all 7 groups render and scroll at 1920×1080 with 29 entries, no page at index ≥ 28
fails to load, `history.db` created under `~/.local/share/MrBrodacz/TaskManager/`, chart CPU cost drops when a
page is hidden.

### Stage 2 — `sections-core` (mockups 01–06)

| Order | File | Action |
|---|---|---|
| 1 | `src/core/GameSuiteModel.{h,cpp}` | CREATE — Steam `.acf`, Proton, Lutris, MangoHud conf/logs, OBS |
| 2 | `src/core/GameMonitor.cpp` | EDIT — expose cmdline-derived mangohud flag, per-game pid map |
| 3 | `src/core/SecurityModel.{h,cpp}` | CREATE |
| 4 | `src/core/PackageModel.{h,cpp}` | CREATE — QtConcurrent per §5.2 |
| 5 | `src/core/PowerProfileModel.{h,cpp}` | CREATE — PPD `HoldProfile`/`ReleaseProfile`, NVML limits |
| 6 | `src/core/SensorsCollector.{h,cpp}` | EDIT — per-sensor min/max, unit, stable id, "power absent reason" |
| 7 | `src/core/GpuCollector.{h,cpp}` | EDIT — expose `powerMinLimit`/`powerMaxLimit`, apply-limit slot |
| 8 | `src/core/JournalModel.{h,cpp}` | EDIT — priority counts, since-presets, raw field dump |
| 9 | `src/qml/components/{GameCard,IntegrationBadge,SensorTable,SensorGroupRow,ProfileCard,ProtectionRow,EventMiniList,AppRow,AppDetailPanel,ConfirmRemoveDialog,SeverityCards,JournalDetailPanel}.qml` | CREATE |
| 10 | `src/qml/pages/GamingPage.qml` | EDIT — `section` property + 4 sections of mockup 01 |
| 11 | `src/qml/pages/HardwarePage.qml` | EDIT — mockup 02 sensor table + history chart |
| 12 | `src/qml/pages/PowerPage.qml` | CREATE — mockup 03 (with D2 relabel) |
| 13 | `src/qml/pages/SecurityPage.qml` | CREATE — mockup 04 |
| 14 | `src/qml/pages/JournalPage.qml` | EDIT — mockup 05 |
| 15 | `src/qml/pages/AppsPage.qml` | CREATE — mockup 06 |
| 16 | `src/qml/Main.qml`, `src/qml/components/Sidebar.qml`, `CMakeLists.txt`, `src/main.cpp`, `i18n/…_pl.ts` | EDIT — register ids 18–20 + aliases |

**Acceptance:** every card on pages 01–06 is bound to a `Monitor.*`/new-model property; FPS, fan RPM and CPU
power show the §4 fallbacks; no dead button.

### Stage 3 — `sections-system` (mockups 07–12)

| Order | File | Action |
|---|---|---|
| 1 | `src/core/MachineInfoModel.{h,cpp}` | CREATE — reuses `AppController::dmiField` logic (`AppController.cpp:193-197`) |
| 2 | `src/core/ConnectionModel.{h,cpp}` | CREATE — `ss` + `/proc/net/*` fallback |
| 3 | `src/core/DiskUsageModel.{h,cpp}` | CREATE — cancellable walker |
| 4 | `src/core/DiagnosticsModel.{h,cpp}` + `src/core/CheckRegistry.{h,cpp}` | CREATE — tri-state OK / Warning / **Not checked** |
| 5 | `src/core/UserSessionModel.{h,cpp}` | EDIT — login timestamp, session type, per-user series |
| 6 | `src/core/ReportExporter.{h,cpp}` | CREATE — shared by 07/12 export buttons |
| 7 | `src/qml/components/{HwCard,MonitorRow,TreemapView,FolderTable,BreadcrumbBar,ConnectionRow,ConnectionDetailCard,UserDetailCard,UserProcessTable,CheckResultRow,DiagLogView}.qml` | CREATE |
| 8 | `src/qml/pages/MachinePage.qml` | CREATE — mockup 07 |
| 9 | `src/qml/pages/ConnectionsPage.qml` | CREATE — mockup 08 |
| 10 | `src/qml/pages/UsersPage.qml` | EDIT — mockup 09 |
| 11 | `src/qml/pages/HistoryPage.qml` | CREATE — mockup 10, reads `HistoryQueryModel` |
| 12 | `src/qml/pages/StorageAnalyzerPage.qml` | CREATE — mockup 11, **read-only** |
| 13 | `src/qml/pages/DiagnosticsPage.qml` | CREATE — mockup 12 |
| 14 | `src/qml/Main.qml`, `Sidebar.qml`, `CMakeLists.txt`, `src/main.cpp`, `i18n/…_pl.ts` | EDIT — ids 21–25 |

**Acceptance:** disk analyzer has no delete affordance and opens Dolphin read-only; diagnostics never shows a
green OK for RAM; history page shows gaps as gaps.

### Stage 4 — `premium` (mockups 13–16 + Settings integration)

| Order | File | Action |
|---|---|---|
| 1 | `src/core/ProfileEngine.{h,cpp}` | CREATE — profile → PPD hold + gamemode + own-PID renice, with restore |
| 2 | `src/core/LayoutModel.{h,cpp}` | CREATE — desktop widget layout, persisted |
| 3 | `src/core/ExportController.{h,cpp}` | CREATE — CSV/JSON from `HistoryStore` |
| 4 | `src/core/BackupController.{h,cpp}` | CREATE — tar.gz of config, rotation |
| 5 | `src/core/ShortcutModel.{h,cpp}` | CREATE — app-scoped, persisted overrides |
| 6 | `src/core/MiniMonitorController.{h,cpp}` | CREATE — window lifecycle + pause |
| 7 | `src/AppController.{h,cpp}` | EDIT — tray menu per mockup 13 |
| 8 | `src/qml/components/{CompactMeterRow,DragGrid,WidgetCatalogRow,ExportDialog,IntegrationCard,ShortcutRow,BackupRow,SettingsTabBar}.qml` | CREATE |
| 9 | `src/qml/windows/MiniMonitorWindow.qml` | CREATE — mockup 13 |
| 10 | `src/qml/pages/DesktopPage.qml` | EDIT — data-driven widgets |
| 11 | `src/qml/pages/LayoutEditorPage.qml` | CREATE — mockup 14 |
| 12 | `src/qml/pages/ProfilesPage.qml` | CREATE — mockup 15 |
| 13 | `src/qml/pages/SettingsPage.qml` | EDIT — 5 tabs incl. Advanced (Polish label `Zaawansowane`; mockup 16) |
| 14 | `src/qml/Main.qml`, `Sidebar.qml`, `CMakeLists.txt`, `src/main.cpp`, `i18n/…_pl.ts` | EDIT — ids 26–28 + shortcut model wiring |

**Acceptance:** tray menu works against the verified `StatusNotifierWatcher`; disabling `miniMonitor.enabled`
destroys the window; every profile switch is reversible; backup/restore round-trips; no shortcut claims to be
system-wide.

### Stage 5 — `quality`

| Order | File | Action |
|---|---|---|
| 1 | `tests/tst_parsers.cpp` | EDIT — parsers for `ss`, `.acf`, `rpm --qf`, `dnf advisory`, udisks property maps |
| 2 | `tests/tst_historystore.cpp`, `tst_diskusage.cpp`, `tst_diagnostics.cpp`, `tst_shortcuts.cpp` | CREATE |
| 3 | `tests/CMakeLists.txt` | EDIT — register each |
| 4 | `src/core/*.cpp`, `src/qml/pages/*.qml` | EDIT — only fixes surfaced by tests |
| 5 | `i18n/mrbrodacz-taskmanager_pl.ts` | EDIT — `lupdate CMakeLists.txt -no-obsolete -ts …` then fill all `type="unfinished"` |
| 6 | `docs/BUILDING.md`, `README.md`, `packaging/rpm/mrbrodacz-taskmanager.spec`, `packaging/flatpak/com.mrbrodacz.TaskManager.json`, `packaging/com.mrbrodacz.TaskManager.desktop` | EDIT — new optional runtime deps (`mangohud`, `gamemoderun`, `udisks2`, `qt6-qtbase-sqlite` plugin), desktop keywords |
| 7 | full build + `ctest` + offscreen smoke + `qmllint-qt6` over `src/qml` | VERIFY |

**Acceptance:** `cmake --build build` clean, `ctest` 100 % pass, offscreen smoke rc 0 with no QML errors, and
the three resolution checks from §3 pass with the sidebar scrollable and no clipped card.

---

## 7. Assumptions and unresolved items

| Item | Status | Note |
|---|---|---|
| `dnf advisory` needs fresh metadata | **Assumption** | Works now (`Security : 0`, metadata 5 min old). Offline → must degrade to the "No data" state (catalog source `Unavailable` / Polish `Brak danych`) with a "last checked" timestamp. |
| journal access depends on `wheel` | **Assumption, guarded** | Verified working here; the group is host-specific, so `SecurityModel`/`JournalModel` must surface `journalctl` stderr instead of an empty table. |
| MangoHud FPS format | **Unresolved — needs a live capture** | No stats file exists on this host. Implement the parser against the documented `mangohud_<pid>_stats.csv` format, but the FPS cards stay in the §4 unavailable state until a real file is observed. Do not ship a parser test that invents a fixture and then claims the feature works. |
| Wayland always-on-top for mini-monitor | **Unresolved (D8)** | Needs a manual check against KDE 6.8.4; fallback text is specified. |
| GPU power-limit write | **Deferred to stage 4** | Requires a polkit round-trip; the read side is fully verified. Not exercised by this analysis to avoid changing host state. |
| Package removal / update | **Deferred** | Requires an interactive sudo password on this workstation (project memory), so an agent cannot validate it end-to-end; the UI must be built against the polkit error path. |
| 48 GB RAM / 3 monitors / "RTX 5060 Ti GDDR7 16 GB" mockup values | **Illustrative only** | Real host: 15.5 GiB RAM, 2 outputs, 16 311 MiB VRAM. Never hardcode mockup numbers (`README.txt`). |

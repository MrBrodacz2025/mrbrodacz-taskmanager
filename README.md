<div align="center">

# MrBrodacz Task Manager

**A native Linux task and system manager — C++20, Qt 6 QML, Kirigami 6.**
No Electron, no Chromium, no fabricated numbers.

Every value on screen comes from `/proc`, `/sys`, NVML, D-Bus or `journalctl`.
When a sensor cannot be read, the UI prints `—` plus the reason.

![License](https://img.shields.io/badge/license-GPL--3.0--or--later-orange)
![Qt](https://img.shields.io/badge/Qt-6.5%2B-41cd52)
![Platform](https://img.shields.io/badge/platform-Linux-blue)
![Build](https://img.shields.io/github/actions/workflow/status/MrBrodacz2025/mrbrodacz-taskmanager/build.yml?label=build)
![Release](https://img.shields.io/github/v/release/MrBrodacz2025/mrbrodacz-taskmanager?label=release)

![App dashboard preview](docs/assets/banner.jpg)

</div>

---

## Contents

* [Why not Electron](#why-not-electron)
* [Install](#install)
* [Screenshots](#screenshots)
* [What is inside](#what-is-inside)
* [Architecture](#architecture)
* [Languages](#languages)
* [Security](#security)
* [Building from source](#building-from-source)
* [Roadmap](#roadmap)
* [License](#license)

---

## Why not Electron

The release build is a single ~7 MB binary, not a 200 MB bundle carrying a browser
engine. `/proc` and `/sys` sampling runs on one worker thread, chart repaints are
skipped while a page is hidden, and history lives in ring buffers. 21 pages, live
charts and full control over processes, services and the journal — all drawn by one
custom `QQuickPaintedItem`.

**Data honesty is a feature, not a detail.** No NVML, a locked DMI path, no
permission for a raw SMART read — each of those shows `—` with an explanation
instead of a plausible-looking guess.

---

## Install

Grab the file for your distribution from [Releases](../../releases):

| Your system | File | Install command |
|---|---|---|
| Fedora, RHEL, CentOS Stream, openSUSE, Mageia | `*-1.fcNN.x86_64.rpm` | `sudo dnf install ./mrbrodacz-taskmanager-*.rpm` |
| Debian, Ubuntu, Linux Mint, Pop!_OS, Zorin | `*_1.1.0-1_amd64.deb` | `sudo apt install ./mrbrodacz-taskmanager_*.deb` |
| Arch, Gentoo, NixOS, anything else | `*.AppImage` | `chmod +x`, run it — nothing is installed |
| Any distribution, from source | `*.tar.xz` | see [Building from source](#building-from-source) |

The RPM and DEB are built on Fedora 45 and Debian 13 "trixie". Every artifact is
executed before it is published: the packaged binary is installed in a clean container,
started headless, and all 21 pages are instantiated. The AppImage is additionally run on
a Fedora system with **zero Qt or KDE packages installed**, because a portable bundle
that only works where its build dependencies happen to live is not portable.

**Requirements:** a Linux desktop (KDE Plasma, GNOME, Hyprland, …), Wayland or X11,
Qt 6 ≥ 6.5 and Kirigami 6 at runtime. Tested on Fedora 45 + Plasma 6 + Qt 6.12.
NVML, `smartctl` and MangoHud are detected at runtime, never required.

Fastest path on any distribution:

```bash
git clone https://github.com/MrBrodacz2025/mrbrodacz-taskmanager.git
cd mrbrodacz-taskmanager
./install.sh              # dependencies (dnf) + build + install to /usr/local
mrbrodacz-taskmanager
```

---

## Screenshots

Every screenshot comes from a running binary. The data is real, sampled from the
system at the moment of capture. The capture environment is an intentionally
isolated container, so the GPU and hardware pages show `—` there rather than
borrowing numbers from someone else's machine.

| | |
|---|---|
| ![Dashboard](docs/screenshots/01-dashboard.png) | ![Processes](docs/screenshots/02-processes.png) |
| **Dashboard** — CPU, GPU, RAM, network and temperature on one screen, 1 s refresh. | **Processes** — sort, search, group by application, kill, nice, affinity, per-process I/O. |
| ![Monitoring](docs/screenshots/03-monitoring.png) | ![CPU](docs/screenshots/04-cpu.png) |
| **Monitoring** — history for CPU / memory / swap / GPU / VRAM / disks / Ethernet / Wi-Fi in a 30–300 s window, with peak and minimum. | **CPU** — per-core load, clocks with boost, load average, package power. |
| ![Disks](docs/screenshots/05-disks.png) | ![Settings](docs/screenshots/06-settings.png) |
| **Disks** — read/write and busy per device, SATA/NVMe type, capacity, SMART through UDisks2. | **Settings** — 8 accents, dark/light/system theme, UI language, alert thresholds, chart colors. |

---

## What is inside

21 pages grouped into five sidebar sections: Overview, Performance, Hardware,
Gaming & media, System.

**Overview**
* **Dashboard** — CPU (usage, per-core, clocks, load), GPU (utilization, VRAM, temperature, power), RAM/swap, disks, network ↓/↑, temperatures, uptime, process count.

**Performance**
* **Monitoring** — separate history charts for CPU, memory, swap, GPU, VRAM, disks, Ethernet and Wi-Fi.
* **CPU · Memory · SWAP · GPU · VRAM · Disks · Ethernet · Wi-Fi** — one page per subsystem, with per-core data, DIMM slots, I/O saturation and interface statistics.

**Hardware**
* **Temperatures** — the full hwmon table: CPU, NVMe, GPU, Wi-Fi, chipset, fan RPM.
* **Power** — power-profiles-daemon / tuned-ppd profiles over D-Bus, GPU power limit and draw.
* **Security** — SELinux state, firewalld, Secure Boot (read-only; it points you at the KDE panels to change anything).

**Gaming & media**
* **Gaming** — automatic Steam/Proton/Wine/Lutris/Gamescope detection with CPU/GPU/VRAM/temperature while playing. Four views in the section: **Games**, **MangoHud** (FPS and frametime only when the overlay writes a log), **OBS** (recording's cost in frames) and **Optimization** (ready-made setting profiles).
* **Autostart** — XDG entries (`~/.config/autostart` plus system-wide), enable/disable, add/remove — no root needed, written as a user override file.
* **Installed Apps** — RPM + Flatpak: count, size, security updates, uninstall with confirmation.

**System**
* **Processes** — name + icon, PID, CPU %, RAM, GPU/VRAM (NVML), disk I/O, user, state, threads; **terminate / force-kill**, **priority (nice)**, **CPU affinity**, and a details panel (`exe`, `cmdline`, `cwd`, environment).
* **Services** — systemd user and system units over D-Bus: start/stop/restart/enable/disable, search, details, log preview; authorization through polkit.
* **Event Log** — journald with filters, a "user session only" switch, and export to a file.
* **Users** — logind sessions (seat, Wayland/X11, active/remote) and CPU/RAM per user.
* **Settings** — accent, theme, UI language, refresh rate, history window, temperature units, tray icon, notification thresholds.

---

## Architecture

```
src/
├── main.cpp              boot, QML engine, translation catalogs
├── AppController.{h,cpp} the single QML ↔ C++ bridge (properties, methods, signals)
├── core/                 22 collectors and models (no Qt Quick anywhere)
│   ├── Parsers.h         pure /proc and /sys parsers — fully covered by tests
│   ├── CpuCollector MemCollector DiskCollector NetCollector SensorsCollector GpuCollector
│   ├── ProcessModel ServiceModel AutostartModel UserSessionModel JournalModel
│   ├── GameMonitor GameSuiteModel PackageModel SecurityModel PowerProfileModel
│   └── HistoryStore      SQLite under ~/.local/share/MrBrodacz/TaskManager
├── ui/LineChartItem      custom chart (QQuickPaintedItem), ~30 fps without scene repaint
└── qml/                  Main.qml + 47 components + 21 pages
```

* **`mtm-sampler` worker thread** — all `/proc` and `/sys` I/O stays off the GUI thread; QML receives finished values through queued signals.
* **Ring buffers** for history instead of copying logs around.
* **D-Bus and `journalctl` are always asynchronous** (QProcess + watchers) — no refresh tick can block the interface.
* **No libsystemd dependency** — D-Bus and `journalctl` give the same data and keep the install smaller.
* **Platform boundary**: every Linux-specific call lives in `src/core/`; the UI layer is platform-neutral. That is what makes a port to other systems feasible (see [Roadmap](#roadmap)).

---

## Languages

The repository is written in English and so are the source strings — every user-facing
label in QML goes through `qsTr()` (1026 calls across 70 files). The application
itself is multilingual: compiled catalogs are loaded at startup and the interface is
rebuilt when you switch language in **Settings**.

| Language | Status | Catalog |
|---|---|---|
| English | complete (source strings) | built in |
| Polish | complete | `i18n/mrbrodacz-taskmanager_pl.ts` |

"Follow system" picks the catalog from the desktop locale and falls back to English
when no catalog matches, so a missing translation can never stop the app from starting.

Adding a language is a translation job, not a code change: run `lupdate` to extract the
strings, translate the new `.ts`, rebuild. `CMakeLists.txt` globs `i18n/*.ts` and the app
discovers the compiled codes at startup, so the language appears in Settings on its own.
`lrelease` runs as part of the normal build. Contributions welcome —
see [CONTRIBUTING](CONTRIBUTING.md).

---

## Security

* The application **never** runs as root. Privileged operations go through systemd →
  **polkit**, which prompts on its own.
* Killing a process, changing priority or affinity only works on processes you own
  (the kernel returns `EPERM` → the UI says so).
* Irreversible actions (`kill -9`, stopping a service, uninstalling a package) require confirmation.
* Unavailable data is reported as `—` with the reason.

Found a vulnerability? See [SECURITY](SECURITY.md) — please use a private advisory
rather than a public issue.

---

## Building from source

Full instructions (Fedora, Debian/Ubuntu, tests, packaging): [docs/BUILDING.md](docs/BUILDING.md).

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
ctest --test-dir build --output-on-failure
./build/mrbrodacz-taskmanager
```

Build dependencies: a C++20 compiler, CMake ≥ 3.22, Qt 6 ≥ 6.5 (Core, Gui, Widgets,
Quick, QuickControls2, Qml, DBus, Concurrent, Network, Sql) and Kirigami 6.

Every `v*` tag runs the GitHub Actions workflow that builds the RPM, the DEB, the
AppImage and the source tarball, and publishes them as a [Release](../../releases).

---

## Roadmap

| # | Task | Status |
|---|---|---|
| 1 | Fedora: RPM, unit tests, headless UI smoke test in CI | ✅ done |
| 2 | Debian/Ubuntu: DEB with the real Kirigami 6 package names | ✅ done |
| 3 | AppImage for every other distribution | ✅ done |
| 4 | **Platform layer** (`src/platform/`) separating `src/core/` from Linux | 🚧 CPU, memory, disk migrated |
| 5 | **Windows backend**: processes (EnumProcesses/PSAPI), CPU (GetSystemTimes), RAM (GlobalMemoryStatusEx), disks (PDH), network (GetIfTable2), services (SCM), event log (EVT), autostart (registry), NVML (`nvml.dll` is native on Windows) | 🚧 planned |
| 6 | **macOS backend**: sysctl, libproc, IOKit | 💭 idea |

**Why there is no Windows build yet.** Two concrete things stand in the way, and both
are measured rather than assumed:

1. **The data layer is Linux-shaped.** 13 files in `src/core/` read `/proc`, `/sys`,
   D-Bus (systemd, logind, UDisks2, PowerProfiles), polkit and `journalctl`. Windows has
   analogues for most of it, but with a different data model — SCM instead of units,
   the Event Log instead of the journal, the registry instead of XDG files.
2. **Kirigami 6 is not packaged for Windows.** 46 QML files import `org.kde.kirigami`
   (54 references: `Kirigami.Icon` ×43, `Kirigami.Theme` ×11, `Kirigami.ColorUtils` ×2,
   `Kirigami.ApplicationWindow` ×1). That surface is narrow enough to shim onto plain
   `QtQuick.Controls` — the app already forces the Basic style and pushes its own
   palette — which would make a Qt-only Windows build possible from upstream Qt.

Shipping an `.exe` before that work exists would give you an application that opens
with empty pages. I would rather not call that "works on Windows". Step 4 is where the
port starts.

**The seam that step 4 opened.** `src/platform/` now sits between the collectors and the
operating system:

- `PlatformTypes.h` — plain value structs (`CpuTicks`, `MemoryCounters`, `CoreClocks`, …)
  with every field optional, so a platform that cannot measure something publishes "—"
  instead of a zero it never read.
- `TelemetrySources.h` — small per-capability interfaces (`ICpuSource`, `IMemorySource`,
  `IDiskSource`) rather than one backend object with a method for everything.
- `Platform.cpp` — picks the backend once at startup. `linux/LinuxSources.cpp` is built
  only when `CMAKE_SYSTEM_NAME` is Linux; a platform with no backend gets null sources
  and every panel reports itself unavailable instead of crashing.

`CpuCollector`, `MemCollector` and `DiskCollector` are written against it — three shapes of
answer, which is what proves the design before the harder ones (D-Bus models, process
control) move across. Adding a Windows backend means adding `src/platform/windows/`, not
editing a collector.

---

## License

GPL-3.0-or-later — full text in [LICENSE](LICENSE), short notice in [COPYING](COPYING).
The application icon (`resources/icons/app.svg`) is my own work and carries the same license.

# Changelog

All notable changes to this project are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the versioning follows
[Semantic Versioning](https://semver.org/).

## [Unreleased]

### Fixed
- The GPU page stopped reporting its own polling as VRAM usage. NVML was initialised
  and shut down on every refresh cycle, and each `nvmlInit()` allocates driver-side
  state that NVML counts as used memory, so the reading oscillated by ~70 MiB per
  second on an otherwise idle card. One NVML session is now reused across refreshes
  and reopened only when the driver goes away underneath it.
- Live lists stopped re-creating their rows on every refresh. The GPU, VRAM, Disks,
  Performance, Dashboard and Hardware pages fed a freshly built device array into
  `Repeater.model` once per second, which made Repeater destroy and rebuild every
  delegate and replay its entry animations — bars grew from zero and charts redrew
  even when the underlying number never changed, such as a disk's fill percentage.
  Those repeaters now model a stable row count and index into the live list, so a
  tick updates the existing rows in place.

## [1.1.0] — 2026-12-28

### Added
- Grouped sidebar navigation (Overview, Performance, Hardware, Games & media, System,
  Preferences) and a shared UI kit: `SectionPageShell`, `DataTable`,
  `UnavailableNotice`.
- Metric history persisted to SQLite under `~/.local/share/MrBrodacz/TaskManager`,
  with byte-size pruning and sample rollup.
- New pages: **Power** (power-profiles-daemon / tuned-ppd profiles), **Security**
  (SELinux, firewalld, Secure Boot), **Installed Apps** (RPM + Flatpak, security
  updates).
- Expanded **Hardware**, **Gaming** and **Event Log** pages.
- Debian packaging (`packaging/debian/`) and CI workflows that build the RPM, the DEB,
  the AppImage and the source tarball on every tag.

### Changed
- The application version has a single source: `project(VERSION)` in `CMakeLists.txt`
  feeds the `MTM_VERSION` macro, which `main.cpp` and `AppController` both read.
- Chart work is suspended while a page is hidden.
- Repository documentation is English-only; the interface stays multilingual through
  Qt translation catalogs.

### Fixed
- Page subtitles on Qt 6.8 (Debian 13, Ubuntu 26.04): `"%1 · %2".arg(a, b)` was rejected
  because the second parameter is a field width, leaving `%2` unsubstituted. The
  Dashboard, Memory and Hardware subtitles now chain `.arg()` calls.

## 1.0.0 — 2026-12-27

### Added
- First packaged release: **Dashboard**, **Processes** (kill, nice, affinity),
  **Performance** charts, **Autostart**, **Services**, **Hardware**, **Users**,
  **Event Log**, **Gaming monitor**, **Settings**.
- RPM packaging (`packaging/rpm/`), Flatpak manifest (`packaging/flatpak/`),
  `install.sh` / `uninstall.sh`, and the Polish translation catalog.

[Unreleased]: ../../compare/v1.1.0...HEAD
[1.1.0]: ../../releases/tag/v1.1.0

# Changelog

All notable changes to this project are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the versioning follows
[Semantic Versioning](https://semver.org/).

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

## [1.0.0] — 2026-12-27

### Added
- First packaged release: **Dashboard**, **Processes** (kill, nice, affinity),
  **Performance** charts, **Autostart**, **Services**, **Hardware**, **Users**,
  **Event Log**, **Gaming monitor**, **Settings**.
- RPM packaging (`packaging/rpm/`), Flatpak manifest (`packaging/flatpak/`),
  `install.sh` / `uninstall.sh`, and the Polish translation catalog.

[1.1.0]: ../../compare/v1.0.0...v1.1.0
[1.0.0]: ../../releases/tag/v1.0.0

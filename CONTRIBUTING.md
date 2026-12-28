# Contributing

Build, test and packaging details: [docs/BUILDING.md](docs/BUILDING.md).
Security issues: [SECURITY.md](SECURITY.md) — **not** a public issue.

The repository, code comments and commit messages are in English. The user interface
is translated through Qt catalogs, so UI strings stay wrapped in `qsTr()` — see
[Adding a language](#adding-a-language).

## Before opening a PR

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
```

QML changes need **two ninja passes** — the AOT cache can still hold the previous
iteration. After editing `src/qml/**`, build a second time before concluding that a
change "does nothing".

Verification without opening a window:

```bash
HOME=/tmp/fresh QT_QPA_PLATFORM=offscreen QT_ASSUME_STDERR_HAS_CONSOLE=1 \
  MTM_SMOKE_PAGES=1 timeout 20 ./build/mrbrodacz-taskmanager
```

Exit code `124` means the app lived until the timeout — that is a pass. `255` means the
QML root never loaded. `QT_ASSUME_STDERR_HAS_CONSOLE=1` is mandatory: without it Qt
swallows the QML warnings that this check exists to catch.

## Code rules

* **C++20, Qt 6 only.** No new dependency without discussing it in an issue first.
* **Support the oldest Qt in the matrix, not the newest.** CI builds against Debian 13
  (Qt 6.8) and Fedora (Qt 6.12). Qt's QML `String.arg()` is a good example:
  `"%1 · %2".arg(a, b)` is silently tolerated by newer Qt and a hard error on 6.8,
  because the second parameter is a field width, not a second value. Chain the calls.
* **New data = a collector in `src/core/` + a parser in `Parsers.h` + a test.** The
  `/proc` and `/sys` parsing logic must stay a pure function so it can be tested against
  fixtures without any I/O.
* **QML never touches the filesystem or D-Bus directly.** Everything goes through
  `AppController` and the models.
* **An unavailable value is `—`, not zero.** A collector returns `-1`/empty and the UI
  shows `UnavailableNotice` with the reason. A "0" fallback counts as a bug.
* **Never block the GUI thread.** `/proc` and `/sys` I/O belongs on the `mtm-sampler`
  thread; external processes run asynchronously through `QProcess` + watchers.
* Formatting: 4 spaces, opening brace on the same line, braces always written out.

## Adding a language

The interface is English by source, translated through `.ts` catalogs:

1. Extract the strings: `lupdate CMakeLists.txt -no-obsolete -ts i18n/mrbrodacz-taskmanager_<code>.ts`
2. Translate the new file (fill every `<translation>` element).
3. Rebuild. `CMakeLists.txt` globs `i18n/*.ts`, and the running app lists whatever
   `.qm` files it finds — no CMake, QML or `main.cpp` edit is needed.

`main.cpp` loads `mrbrodacz-taskmanager_<code>.qm` and falls back to English when a
catalog is missing, so a partial translation can never break startup. Language names in Settings come from `QLocale::nativeLanguageName()`, so they are
already correct for any code Qt knows about.

## Versioning

A version bump touches **four** places at once: `project(... VERSION ...)` in
`CMakeLists.txt`, `Version:` in `packaging/rpm/mrbrodacz-taskmanager.spec`, the
`%changelog` entry (with the true weekday name, or rpmbuild warns), and `VERSION` in
docs/BUILDING.md. A `vX.Y.Z` tag runs CI and publishes the Release.

## What not to do

* Do not add a `libsystemd` dependency — D-Bus and `journalctl` already provide the same data.
* Do not write platform-specific code outside `src/core/` — that directory is the port boundary.
* Do not commit `build/`, `dist/` or `*.qm` — they are in `.gitignore`.

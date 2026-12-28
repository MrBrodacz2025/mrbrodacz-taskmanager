# Build & packaging

Written against Fedora 45 (x86_64) and Debian 13 "trixie". Run every command from the
project root.

## 1. Dependencies

Fedora / RHEL / openSUSE:

```bash
sudo dnf install -y \
    gcc-c++ cmake ninja-build extra-cmake-modules \
    qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qttools-devel qt6-linguist \
    kf6-kirigami-devel desktop-file-utils \
    qt6-qtbase-private-devel rpm-build
```

Debian / Ubuntu:

```bash
sudo apt install -y \
    build-essential cmake ninja-build extra-cmake-modules pkg-config \
    qt6-base-dev qt6-declarative-dev qt6-tools-dev qt6-l10n-tools \
    libkirigami-dev qml6-module-org-kde-kirigami \
    qt6-qpa-plugins libqt6sql6-sqlite desktop-file-utils dpkg-dev
```

| Component | Why |
|---|---|
| `qt6-qtbase-devel` / `qt6-base-dev`, `qt6-qtdeclarative-devel` / `qt6-declarative-dev` | Qt 6 Core/Gui/Qml/Quick and `qt_add_qml_module` |
| `kf6-kirigami-devel` / `libkirigami-dev` | Kirigami 6 components (`org.kde.kirigami`) |
| `extra-cmake-modules` | KDE CMake settings (CMake does not require ECM directly, but it eases integration) |
| `qt6-qttools-devel` / `qt6-l10n-tools` | `lupdate` / `lrelease` for the translation catalogs. Optional: without them the build still succeeds and the UI stays English |
| NVML, `smartctl`, MangoHud | **Not dependencies** — detected at runtime; when absent those sections show `—` |

Check the Qt version with `qmake6 -query QT_VERSION` (needs ≥ 6.5; built against 6.8.2
on Debian 13 and 6.12.1 on Fedora 45).

## 2. Build

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
./build/mrbrodacz-taskmanager        # run directly, no install needed
```

System install (defaults to `/usr/local`; override with `--prefix`):

```bash
./install.sh                          # deps + build + tests + install
# or manually:
sudo cmake --install build
```

Uninstall:

```bash
./uninstall.sh                        # add --purge to remove user config too
```

For debugging use `-DCMAKE_BUILD_TYPE=Debug`, and in QML
`QML_IMPORT_TRACE=1 QT_LOGGING_RULES="qt.qml.import=true"`.

**QML edits need two ninja passes.** The QML AOT cache can still hold the previous
iteration, so a change can look like it did nothing. Build twice before concluding that.

## 3. Tests

```bash
cmake --build build -t tst_parsers && ./build/tests/tst_parsers
ctest --test-dir build --output-on-failure
```

The tests cover the pure `/proc` and `/sys` parsers and the time-window series logic
(`src/core/Parsers.h`, `src/core/Series.h`) — no I/O, fixture data only.

Headless UI verification, without opening a window:

```bash
HOME=/tmp/fresh QT_QPA_PLATFORM=offscreen QT_ASSUME_STDERR_HAS_CONSOLE=1 \
  MTM_SMOKE_PAGES=1 timeout 20 ./build/mrbrodacz-taskmanager
```

Exit `124` means the app survived until the timeout — a pass. Exit `255` means the QML
root never loaded. `QT_ASSUME_STDERR_HAS_CONSOLE=1` is required, otherwise Qt discards
the QML warnings this check is for.

## 4. Translations

The source strings are English. Catalogs live in `i18n/`, one `.ts` per language
(`mrbrodacz-taskmanager_pl.ts` for Polish). After changing UI strings:

```bash
lupdate CMakeLists.txt -no-obsolete -ts i18n/mrbrodacz-taskmanager_pl.ts
# fill in the missing translations (Qt Linguist or a text editor)
```

`qt_add_translations(... RESOURCE_PREFIX /i18n)` compiles the `.qm` files into the
application's resources; the list it is given is a `file(GLOB … CONFIGURE_DEPENDS
i18n/*.ts)`, so a new `.ts` is compiled after one reconfigure. At startup `main.cpp`
scans the same prefixes for `mrbrodacz-taskmanager_??.qm` and builds the Settings list
from what exists. Switching language reloads the QML tree. If no compiled catalog is
found the UI stays English — a fallback, never an error.

## 5. RPM

```bash
VERSION=$(sed -n 's/^project(.*VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt | head -1)
git archive --prefix=mrbrodacz-taskmanager-$VERSION/ HEAD | gzip > /tmp/src.tar.gz
mkdir -p ~/rpmbuild/{SOURCES,SPECS,BUILD,RPMS,SRPMS}
tar -xzf /tmp/src.tar.gz -C /tmp
( cd /tmp && tar -cJf ~/rpmbuild/SOURCES/mrbrodacz-taskmanager-$VERSION.tar.xz \
    mrbrodacz-taskmanager-$VERSION )
cp packaging/rpm/mrbrodacz-taskmanager.spec ~/rpmbuild/SPECS/
rpmbuild -bb ~/rpmbuild/SPECS/mrbrodacz-taskmanager.spec
sudo dnf install ~/rpmbuild/RPMS/x86_64/mrbrodacz-taskmanager-$VERSION-*.rpm
```

The `%changelog` entry must carry the real weekday name (`date "+%a"`), or rpmbuild warns
about an invalid date.

## 6. DEB

The packaging lives in `packaging/debian/`; the build expects the Debian directory name,
so it is copied into place first:

```bash
VERSION=$(sed -n 's/^project(.*VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt | head -1)
NAME=mrbrodacz-taskmanager-$VERSION
git archive --prefix=$NAME/ HEAD | tar -x -C /tmp
cp -a packaging/debian /tmp/$NAME/debian
( cd /tmp && tar -cJf ${NAME}_$VERSION.orig.tar.xz $NAME )
( cd /tmp/$NAME && dpkg-buildpackage -us -uc -b )
sudo apt install /tmp/mrbrodacz-taskmanager_${VERSION}-1_$(dpkg --print-architecture).deb
```

Targeted archives: Debian 13 "trixie" (Qt 6.8.2, Kirigami 6.13.0) and Ubuntu 26.04
(Kirigami 6.24.0). Ubuntu 24.04 is **not** a target — its archive ships Kirigami 5 only,
and no Kubuntu backport of the Kirigami source exists for it.

## 7. AppImage

The AppImage is what covers distributions that use neither RPM nor DEB (Arch, Gentoo,
NixOS, …). It is built in a Debian container by `.github/workflows/release.yml`: the app
is installed into an `AppDir`, the Qt and Kirigami QML import trees are copied in by hand
because QML imports are invisible to `ldd`, and `linuxdeploy` + `linuxdeploy-plugin-qt`
bundle the shared libraries and squash everything.

The published AppImage is verified by running it on a Fedora base with no Qt or KDE
packages installed.

## 8. Flatpak — sandbox limitations (read before distributing)

```bash
flatpak install org.kde.Platform//6.8 org.kde.Sdk//6.8   # once
flatpak-builder --user --install --force-clean flatpak-build \
    packaging/flatpak/com.mrbrodacz.TaskManager.json
flatpak run com.mrbrodacz.TaskManager
```

The manifest is **experimental**. Even with the permissions it uses (`--allow=devel`,
`--socket=session-bus`, `--filesystem=host:ro` — all "tainted" and rejected by Flathub),
Flatpak can never deliver full system-manager functionality:

* **PID namespace**: without `devel`, the Processes page sees only sandbox processes.
* **NVML/GPU**: `/dev/nvidia*` and `libnvidia-ml` are unavailable → the GPU section shows
  `—` instead of invented values (the amdgpu sysfs backend may work through `host:ro`).
* **System bus / polkit**: unavailable — system units and journal logs outside your
  session are unreachable; only the *user* scope works.
* **Autostart**: `$XDG_CONFIG_HOME` is `~/.var/app/...`, so a sandboxed autostart entry
  never runs on the host.
* **hwmon/DMI**: reading depends on how bwrap mounts `/sys`; SMART and most DMI fields
  need root, so they are unavailable in the sandbox.
* **Notifications**: work through the portal / freedesktop notifications if the session
  exposes `session-bus`.

Conclusion: for daily use, **RPM / DEB / install.sh**. Flatpak is a UI demo
(Dashboard and Performance with `host:ro`).

## 9. Installing without root

The application does not need root. It runs from `/usr/local` or straight out of the
project directory (`./build/mrbrodacz-taskmanager`). Operations on system units delegate
to the KDE polkit agent — if no agent is running, the operation returns a readable
authorization error instead of an unexplained refusal.

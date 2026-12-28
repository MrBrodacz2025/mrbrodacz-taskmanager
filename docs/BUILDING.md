# Budowanie i pakietowanie / Build & packaging

Dokumentacja dla Fedora 45 (x86_64). Wszystkie polecenia z katalogu głównego projektu.

## 1. Zależności

```bash
sudo dnf install -y \
    gcc-c++ cmake ninja-build extra-cmake-modules \
    qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qttools-devel qt6-linguist \
    kf6-kirigami-devel desktop-file-utils \
    qt6-qtbase-private-devel rpm-build
```

| Pakiet | Po co |
|---|---|
| `qt6-qtbase-devel`, `qt6-qtdeclarative-devel` | Qt 6 Core/Gui/Qml/Quick + QML moduły, `qt_add_qml_module` |
| `kf6-kirigami-devel` | komponenty Kirigami 6 (`org.kde.kirigami`) |
| `extra-cmake-modules` | ustawienia KDE (draft; CMake nie wymaga ECM wprost, ale ułatwia integrację) |
| `qt6-qttools-devel` / `qt6-linguist` | `lupdate`/`lrelease` dla katalogu PL (opcjonalne — bez nich build przechodzi, UI zostaje EN) |
| NVML, smartctl, MangoHud | **nie są zależnościami** — wykrywane w locie; brak = sekcje pokazują „—” |

Sprawdzenie wersji Qt: `qmake6 -query QT_VERSION` (oczekiwane ≥ 6.5; testowano na 6.12).

## 2. Build

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
./build/mrbrodacz-taskmanager        # bezpośrednio, bez instalacji
```

Instalacja systemowa (domyślnie `/usr/local`; nadpisz `--prefix`):

```bash
./install.sh                          # deps + build + testy + install
# albo ręcznie:
sudo cmake --install build
```

Odinstalowanie:

```bash
./uninstall.sh                        # add --purge for user config too
```

Debug: `-DCMAKE_BUILD_TYPE=Debug`, w QML przyda się
`QML_IMPORT_TRACE=1 QT_LOGGING_RULES="qt.qml.import=true"`.

## 3. Testy

```bash
cmake --build build -t tst_parsers && ./build/tests/tst_parsers
ctest --test-dir build --output-on-failure
```

Testy pokrywają czyste parsery `/proc` i `/sys` oraz okno czasowe serii
(`src/core/Parsers.h`, `src/core/Series.h`) — bez I/O, na fixture'ach.

## 4. Tłumaczenia (PL)

Katalog źródłowy: `i18n/mrbrodacz-taskmanager_pl.ts`. Po zmianie stringów
w `src/`:

```bash
lupdate CMakeLists.txt -no-obsolete -ts i18n/mrbrodacz-taskmanager_pl.ts
# uzupełnij brakujące tłumaczenia (Qt Linguist albo edytor tekstu)
```

`qt_add_translations(... RESOURCE_PREFIX /i18n)` kompiluje `.qm` do zasobów
aplikacji; przełączenie języka w Ustawieniach przeładowuje drzewo QML.
Brak skompilowanego katalogu → UI zostaje angielski (fallback, bez błędu).

## 5. RPM

```bash
sh -c 'cd packaging/rpm && rpmbuild -bb --define "_sourcedir $(pwd)" \
      --define "_topdir $HOME/rpmbuild" mrbrodacz-taskmanager.spec' # wymaga tar.xza źródeł w SOURCES
```

Wygodniej przez `git-archive`/tarball:

```bash
VERSION=1.1.0
git archive --prefix=mrbrodacz-taskmanager-$VERSION/ HEAD | gzip > /tmp/src.tar.gz
mkdir -p ~/rpmbuild/{SOURCES,SPECS,BUILD,RPMS,SRPMS}
tar -xzf /tmp/src.tar.gz -C /tmp
( cd /tmp && tar -cJf ~/rpmbuild/SOURCES/mrbrodacz-taskmanager-$VERSION.tar.xz \
    mrbrodacz-taskmanager-$VERSION )
cp packaging/rpm/mrbrodacz-taskmanager.spec ~/rpmbuild/SPECS/
rpmbuild -bb ~/rpmbuild/SPECS/mrbrodacz-taskmanager.spec
sudo dnf install ~/rpmbuild/RPMS/x86_64/mrbrodacz-taskmanager-$VERSION-*.rpm
```

## 6. Flatpak — OGRANICZENIA PIASKOWNICY (przeczytaj przed dystrybucją)

```bash
flatpak install org.kde.Platform//6.8 org.kde.Sdk//6.8   # raz
flatpak-builder --user --install --force-clean flatpak-build \
    packaging/flatpak/com.mrbrodacz.TaskManager.json
flatpak run com.mrbrodacz.TaskManager
```

Manifest jest **eksperymentalny**. Nawet z uprawnieniami, których używa
(`--allow=devel`, `--socket=session-bus`, `--filesystem=host:ro` — wszystkie
„tainted” i nieakceptowane przez Flathub), Flatpak nigdy nie da pełnej
funkcjonalności menedżera systemu:

* **PID namespace**: bez `devel` karta Procesy widzi tylko procesy sandboxa.
* **NVML/GPU**: `/dev/nvidia*` i `libnvidia-ml` nie są dostępne → sekcja GPU
  pokaże „—” zamiast zmyślonych wartości (backend sysfs amdgpu bywa dostępny przez `host:ro`).
* **system bus / polkit**: niedostępny — jednostki systemowe i log journal
  poza sesją użytkownika są nieosiągalne; działa tylko scope *user*.
* **Autostart**: pliki w `$XDG_CONFIG_HOME` to katalog `~/.var/app/...`;
  wpis „użytkownika autostart” w sandboksie nie uruchomi się na hoście.
* **hwmon/DMI**: odczyt zależy od montowania `/sys` przez bwrap; SMART
  i większość pól DMI wymagają roota, więc w sandboxie są nieosiągalne.
* **Powiadomienia**: działają przez portal/freedesktop notifications, jeśli
  sesja udostępnia `session-bus`.

Wniosek: do codziennego użytku na Fedorze — **RPM / install.sh**.
Flatpak nadaje się do demo UI (Pulpit/Wydajność przy `host:ro`).

## 7. Instalacja bez uprawnień root

Aplikacja nie potrzebuje roota. Działa z `/usr/local` lub nawet z katalogu
projektu (`./build/mrbrodacz-taskmanager`). Operacje na jednostkach
systemowych delegują do polkit agenta KDE — jeśli agent nie jest uruchomiony,
operacja zwróci czytelny błąd autoryzacji zamiast „odmowy” bez powodu.

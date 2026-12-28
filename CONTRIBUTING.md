# Contributing

Build, test and packaging entry points: [docs/BUILDING.md](docs/BUILDING.md).
Security issues: [SECURITY.md](SECURITY.md) — **not** a public issue.

## Zanim otworzysz PR

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
```

Zmiany w QML wymagają **dwóch przejść ninja** — cache AOT bywa aktualny z poprzedniej
iteracji. Po edycji `src/qml/**` przebuduj drugi raz, zanim uznasz, że zmiana „nie działa".

Weryfikacja bez uruchamiania okna:

```bash
HOME=/tmp/fresh QT_QPA_PLATFORM=offscreen QT_ASSUME_STDERR_HAS_CONSOLE=1 \
  MTM_SMOKE_PAGES=1 timeout 20 ./build/mrbrodacz-taskmanager
```

Kod wyjścia `124` znaczy, że aplikacja żyła do timeoutu — to sukces. `255` = nie
utworzono korzenia QML. `QT_ASSUME_STDERR_HAS_CONSOLE=1` jest obowiązkowy, bo bez
niego Qt połyka ostrzeżenia QML.

## Zasady kodu

* **C++20, Qt6-only.** Bez nowych zależności bez dyskusji w issue.
* **Nowe dane = nowy kolektor w `src/core/` + parser w `Parsers.h` + test.** Logika
  parsowania `/proc`/`sysfs` musi pozostać funkcją czystą, żeby dało ją przetestować
  na fixture'ach bez I/O.
* **QML nie dotyka systemu plików ani D-Busa bezpośrednio.** Wszystko przez
  `AppController` i modele.
* **Wartość niedostępna to `—`, nie zero.** Kolektor zwraca `-1`/pusty, UI pokazuje
  `UnavailableNotice` z powodem. Fallback „0" jest traktowany jak błąd.
* **Nie blokuj wątku GUI.** I/O z `/proc` i `/sys` w wątku `mtm-sampler`, procesy
  zewnętrzne wyłącznie asynchronicznie.
* Nowe stringi UI wymagają tłumaczenia: `lupdate CMakeLists.txt -no-obsolete -ts
  i18n/mrbrodacz-taskmanager_pl.ts`.
* Formatowanie: 4 spacje, `{` w tej samej linii, nawiasy klamrowe zawsze.

## Wersjonowanie

Bump wersji to **cztery** miejsca naraz: `project(... VERSION ...)` w
`CMakeLists.txt`, `Version:` w `packaging/rpm/mrbrodacz-taskmanager.spec`, wpis
`%changelog` (z prawdziwym dniem tygodnia) oraz `VERSION` w `docs/BUILDING.md`.
Tag `vX.Y.Z` odpala CI i publikuje Release.

## Czego nie robić

* Nie dodawać zależności od `libsystemd` — D-Bus i `journalctl` dają te same dane.
* Nie pisać kodu platformowego poza `src/core/` (granica portu na inne OS-y).
* Nie commitować `build/`, `dist/`, `*.qm` — są w `.gitignore`.

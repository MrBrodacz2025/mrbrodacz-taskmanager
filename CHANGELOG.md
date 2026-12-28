# Changelog

Wszystkie istotne zmiany są udokumentowane tutaj. Format oparty na
[Keep a Changelog](https://keepachangelog.com/pl/1.1.0/), wersjonowanie zgodne z
[Semantic Versioning](https://semver.org/lang/pl/).

## [1.1.0] — 2026-12-27

### Dodane
- Grupowana nawigacja boczna (sekcje: Przegląd, Wydajność, Sprzęt, Gry i multimedia,
  System, Preferencje) i wspólny zestaw komponentów UI: `SectionPageShell`,
  `DataTable`, `UnavailableNotice`.
- Historia metryk zapisywana do SQLite w `~/.local/share/MrBrodacz/TaskManager`
  z przetrząsaniem po rozmiarze pliku i rolowaniem próbek.
- Nowe sekcje: **Zasilanie** (profile power-profiles-daemon / tuned-ppd),
  **Bezpieczeństwo** (SELinux, firewalld, Secure Boot), **Aplikacje i pakiety**
  (RPM + Flatpak, aktualizacje bezpieczeństwa).
- Rozbudowane karty **Sprzęt**, **Gry** i **Dziennik**.
- Praca wykresów wstrzymana, gdy karta jest niewidoczna.

### Zmienione
- Wersja aplikacji ma jedno źródło: `project(VERSION)` w `CMakeLists.txt`
  trafia do makra `MTM_VERSION`, z którego czytają `main.cpp` i `AppController`.

## [1.0.0] — 2026-12-27

### Dodane
- Pierwsze wydanie pakietowane: **Pulpit**, **Procesy** (zabijanie, nice, affinity),
  **Wydajność** (wykresy na żywo), **Autostart**, **Usługi**, **Sprzęt**,
  **Użytkownicy**, **Dziennik**, **Monitor gier**, **Ustawienia**.
- Pakietowanie RPM (`packaging/rpm/`), manifest Flatpak (`packaging/flatpak/`),
  skrypty `install.sh` / `uninstall.sh`, katalog tłumaczenia PL.

[1.1.0]: ../../compare/v1.0.0...v1.1.0
[1.0.0]: ../../releases/tag/v1.0.0

<div align="center">

# MrBrodacz Task Manager

**Natywny menedżer zadań i monitor systemu dla Linuksa — C++20, Qt 6 QML, Kirigami 6.**
Zero Electrona, zero Chromiuma, zero zmyślonych danych.

*Native Linux task & system manager in C++20 + Qt 6 QML + Kirigami 6. No Electron,
no fabricated values — every number comes from `/proc`, `/sys`, NVML, D-Bus or `journalctl`.*

![License](https://img.shields.io/badge/license-GPL--3.0--or--later-orange)
![Qt](https://img.shields.io/badge/Qt-6.5%2B-41cd52)
![Platform](https://img.shields.io/badge/platform-Linux-blue)
![Release](https://img.shields.io/github/v/release/MrBrodacz2025/mrbrodacz-taskmanager?label=release)

![App dashboard preview](docs/assets/banner.png)

</div>

---

## Spis treści / Contents

* [Dlaczego nie Electron](#dlaczego-nie-electron)
* [Platformy i instalacja](#platformy-i-instalacja)
* [Zrzuty ekranu](#zrzuty-ekranu)
* [Co jest w środku](#co-jest-w-środku)
* [Architektura](#architektura)
* [Bezpieczeństwo](#bezpieczeństwo)
* [Budowanie od zera](#budowanie-od-zera)
* [Roadmapa](#roadmapa)
* [Licencja](#licencja)

---

## Dlaczego nie Electron

Aplikacja to ~13 MB binarki zamiast ~200 MB pakietu z Chromium w środku. Próbkowanie
`/proc` i `/sys` działa w jednym wątku roboczym, wykresy pracują tylko na widocznej
karcie, a historia trzyma się w buforach pierścieniowych. 21 kart, wykresy na żywo
i pełna kontrola nad procesami, usługami i dziennikiem — wszystko rysowane przez
jeden własny `QQuickPaintedItem`.

**Uczciwość danych to funkcja, nie detal.** Jeśli czujnik jest niedostępny
(brak NVML, zamknięta ścieżka DMI, brak uprawnień), interfejs pokazuje `—` wraz z
powodem. Nigdy nie zobaczysz tu liczby z sufitu.

> The app is a 13 MB binary, not a 200 MB Chromium bundle. When a sensor is
> unavailable the UI prints `—` plus the reason — never a made-up number.

---

## Platformy i instalacja

| Platforma | Status | Jak zainstalować |
|---|---|---|
| **Fedora / RHEL / openSUSE** | ✅ pełna funkcjonalność | RPM z [Releases](../../releases) — `sudo dnf install ./mrbrodacz-taskmanager-*.rpm` |
| **Debian / Ubuntu / Linux Mint** | ✅ pełna funkcjonalność | DEB z [Releases](../../releases) — `sudo apt install ./mrbrodacz-taskmanager_*.deb` |
| **Dowolna inna dystrybucja** | ✅ działa | **AppImage** z [Releases](../../releases) — `chmod +x`, odpal, nic nie instalujesz |
| **Flatpak** | ⚠️ demo UI | `packaging/flatpak/` — piaskownica odcina procesy, GPU i usługi systemowe ([dlaczego](docs/BUILDING.md#6-flatpak--ograniczenia-piaskownicy-przeczytaj-przed-dystrybucją)) |
| **Windows** | 🚧 w planach | Brak buildu — patrz [Roadmapa](#roadmapa) |

Wymagane środowisko graficzne: **KDE Plasma** (lub dowolne desktopowe z Qt 6 QML
i Kirigami 6). Sesja **Wayland albo X11**. Testowane na Fedora 45 + Plasma 6 + Qt 6.12.

### Najszybszy start

```bash
git clone https://github.com/MrBrodacz2025/mrbrodacz-taskmanager.git
cd mrbrodacz-taskmanager
./install.sh              # zależności (dnf) + build + instalacja do /usr/local
mrbrodacz-taskmanager
```

---

## Zrzuty ekranu

Każdy zrzut pochodzi z działającej binarki. Dane są prawdziwe, pobrane z systemu
w momencie zdjęcia; środowisko pokazowe jest celowo odizolowane, więc karty GPU i
sprzętowe mają tam `—` zamiast wartości z cudzej maszyny.

| | |
|---|---|
| ![Pulpit](docs/screenshots/01-dashboard.png) | ![Procesy](docs/screenshots/02-processes.png) |
| **Pulpit** — CPU, GPU, RAM, sieć i temperatura na jednym ekranie, odświeżanie co 1 s. | **Procesy** — sortowanie, szukanie, grupa po aplikacji, kill, nice, affinity, IO na proces. |
| ![Monitoring](docs/screenshots/03-monitoring.png) | ![CPU](docs/screenshots/04-cpu.png) |
| **Monitoring** — historia CPU/Pamięci/SWAP/GPU/VRAM/Dysków/Ethernetu/Wi-Fi w oknie 30–300 s, peak i minimum w oknie. | **CPU** — obciążenie per-rdzeń, zegar z boostem, load average, moc pakietu. |
| ![Dyski](docs/screenshots/05-disks.png) | ![Ustawienia](docs/screenshots/06-settings.png) |
| **Dyski** — odczyt/zapis i busy per urządzenie, typ SATA/NVMe, pojemność, SMART przez UDisks2. | **Ustawienia** — 8 akcentów, motyw ciemny/jasny/system, język PL/EN, progi alertów, kolory wykresów. |

---

## Co jest w środku

21 kart pogrupowanych w pięć sekcji bocznych:

**Przegląd**
* **Pulpit** — CPU (użycie, per-rdzeń, zegar, load), GPU (util, VRAM, temperatura, moc), RAM/SWAP, dyski, sieć ↓/↑, temperatury, uptime, liczba procesów.

**Wydajność**
* **Monitoring** — osobne wykresy historii dla CPU, RAM, SWAP, GPU, VRAM, dysków, Ethernetu i Wi-Fi.
* **CPU · Pamięć · SWAP · GPU · VRAM · Dyski · Ethernet · Wi-Fi** — jedna karta na podsystem, z per-rdzeniami, slotami DIMM, iostatem i statystykami interfejsów.

**Sprzęt**
* **Temperatury** — pełna tablica hwmon: CPU, NVMe, GPU, Wi-Fi, mostek północny, wentylatory RPM.
* **Zasilanie** — profile power-profiles-daemon / tuned-ppd przez D-Bus, limit i pobór mocy GPU.
* **Bezpieczeństwo** — stan SELinux, firewalld, Secure Boot (odczyt, bez zmian — kieruje do paneli KDE).

**Aplikacje i gry**
* **Gry** — automatyczne wykrywanie Steam/Proton/Wine/Lutris/Gamescope, CPU/GPU/VRAM/temperatura podczas gry. Cztery widoki w sekcji: **Gry**, **MangoHud** (FPS i frametime tylko gdy overlay zapisuje log), **OBS** (wpływ nagrywania na klatki) i **Optymalizacja** (gotowe profile ustawień).
* **Autostart** — wpisy XDG (`~/.config/autostart` + systemowe), włącz/wyłącz, dodaj/usuń — bez roota, przez plik nadpisań użytkownika.
* **Aplikacje i pakiety** — RPM + Flatpak: liczba, rozmiar, aktualizacje bezpieczeństwa, odinstalowanie z potwierdzeniem.

**System**
* **Procesy** — nazwa + ikona, PID, CPU %, RAM, GPU/VRAM (NVML), IO dysku, użytkownik, stan, wątki; **zakończ / wymuś**, **priorytet (nice)**, **CPU affinity**, panel szczegółów (`exe`, `cmdline`, `cwd`, zmienne środowiskowe).
* **Usługi** — jednostki systemd user i system przez D-Bus: start/stop/restart/enable/disable, wyszukiwarka, szczegóły, podgląd logów; autoryzacja polkit.
* **Dziennik** — journald z filtrami, przełącznik „tylko sesja użytkownika”, eksport do pliku.
* **Użytkownicy** — sesje logind (seat, Wayland/X11, aktywna/zdalna) i zużycie CPU/RAM na użytkownika.
* **Ustawienia** — akcent, motyw, język PL/EN, częstotliwość odświeżania, okno historii, jednostki temperatury, zasobnik, progi powiadomień.

---

## Architektura

```
src/
├── main.cpp              boot, QML engine, tłumaczenia
├── AppController.{h,cpp} jedyny most QML ↔ C++ (właściwości, metody, sygnały)
├── core/                 22 kolektory i modele (bez Qt Quick)
│   ├── Parsers.h         czyste parsery /proc i /sys — w 100% pokryte testami
│   ├── CpuCollector MemCollector DiskCollector NetCollector SensorsCollector GpuCollector
│   ├── ProcessModel ServiceModel AutostartModel UserSessionModel JournalModel
│   ├── GameMonitor GameSuiteModel PackageModel SecurityModel PowerProfileModel
│   └── HistoryStore      SQLite w ~/.local/share/MrBrodacz/TaskManager
├── ui/LineChartItem      własny wykres (QQuickPaintedItem), ~30 fps bez odświeżania sceny
└── qml/                  Main.qml + 47 komponentów + 21 stron
```

* **Wątek roboczy `mtm-sampler`** — całe I/O z `/proc` i `/sys` poza wątkiem GUI;
  QML dostaje gotowe wartości kolejkowanymi sygnałami.
* **Bufory pierścieniowe** historii zamiast kopiowania logów.
* **D-Bus i `journalctl` wyłącznie asynchronicznie** (QProcess + watchers) — żaden
  tick odświeżania nie blokuje interfejsu.
* **Brak zależności od libsystemd** — D-Bus + `journalctl` dają te same dane, a
  instalacja jest mniejsza.
* **Granica platformy**: cały kod zależny od Linuksa siedzi w `src/core/`, warstwa
  UI jest czysto platformowo-neutralna. To dzięki temu port na inne systemy jest
  wykonalny (patrz [Roadmapa](#roadmapa)).

---

## Bezpieczeństwo

* Aplikacja **nigdy** nie działa jako root. Przywilejowane operacje idą przez
  systemd → **polkit**, który sam pyta o uprawnienia.
* Zabijanie procesu, zmiana priorytetu i affinity działają tylko na procesach,
  które możesz kontrolować (jądro zwraca `EPERM` → komunikat w UI).
* Akcje nieodwracalne (`kill -9`, stop usługi, odinstaluj pakiet) wymagają potwierdzenia.
* Niedostępne dane mają status `—` i wyjaśnienie przyczyny.

Znalazłeś podatność? Otwórz issue — patrz [SECURITY](SECURITY.md).

---

## Budowanie od zera

Pełna instrukcja (Fedora, Debian/Ubuntu, testy, pakietowanie): [docs/BUILDING.md](docs/BUILDING.md).

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
ctest --test-dir build --output-on-failure
./build/mrbrodacz-taskmanager
```

Zależności budowania to Qt 6 ≥ 6.5 (Core, Gui, Widgets, Quick, QuickControls2, Qml,
DBus, Concurrent, Network, Sql), Kirigami 6, CMake ≥ 3.22 i kompilator z C++20.
NVML, smartctl i MangoHud **nie są zależnościami** — są wykrywane w locie.

Każdy tag `v*` odpala GitHub Actions, który buduje RPM, DEB, AppImage i tarball
źródłowy i publikuje je jako [Release](../../releases).

---

## Roadmapa

| Kolejność | Zadanie | Stan |
|---|---|---|
| 1 | Fedora: RPM, testy, smoke test UI w CI | ✅ gotowe |
| 2 | Debian/Ubuntu: DEB + backport zależności Kirigami 6 | 🔜 w toku |
| 3 | AppImage dla reszty dystrybucji | 🔜 w toku |
| 4 | **Warstwa platformowa** (`IPlatformBackend`) odzielająca `src/core/` od Linuksa | 🚧 projektowane |
| 5 | **Backend Windows**: procesy (EnumProcesses/PSAPI), CPU (GetSystemTimes), RAM (GlobalMemoryStatusEx), dyski (PDH), sieć (GetIfTable2), usługi (SCM), dziennik (EVT), autostart (rejestr), NVML (nvml.dll działa na Windows natywnie) | 🚧 planowane |
| 6 | **Backend macOS**: sysctl, libproc, IOKit | 💭 pomysł |

**Dlaczego Windows nie jest jeszcze gotowy.** Kolektory czytają `/proc`, `/sys`,
D-Bus (systemd, logind, UDisks2, PowerProfiles), polkit i `journalctl`. Na Windows
te źródła nie istnieją, a ich odpowiedniki mają inny model danych (SCM zamiast
jednostek, Event Log zamiast journala, rejestr zamiast plików XDG). Wypuszczenie
`.exe` przed portem dałoby aplikację, która uruchamia się z pustymi kartami —
wolę tego nie udostępniać jako „działa na Windows". Port zaczyna się od punktu 4.

---

## Licencja

GPL-3.0-or-later — pełny tekst w [LICENSE](LICENSE), skrót w [COPYING](COPYING).
Ikona aplikacji (`resources/icons/app.svg`) jest mojego autorstwa i jest objęta tą
samą licencją.

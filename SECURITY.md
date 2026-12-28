# Security Policy / Polityka bezpieczeństwa

## Zakres

MrBrodacz Task Manager jest narzędziem **uprzywilejowanym z natury**: pokazuje
procesy, pozwala je zabijać, zmieniać priorytet, zarządzać jednostkami systemd i
czytać dziennik systemowy. Sekcja dotyczy samej aplikacji, nie Twojej dystrybucji.

## Czego aplikacja **nie** robi

* Nie działa jako root i nie wywołuje `sudo`. Przywilejowane operacje idą przez
  D-Bus systemd, a autoryzację wymusza **polkit** (agent KDE pyta o hasło).
* Nie pobiera i nie wysyła danych sieciowych — jedynym wyjątkiem jest lokalne
  `dnf`/`flatpak` odpytywane w karcie Aplikacje oraz `journalctl`/`systemctl`
  wywoływane lokalnie.
* Nie zapisuje nic poza `~/.config/MrBrodacz/` (ustawienia) i
  `~/.local/share/MrBrodacz/TaskManager/` (historia metryk w SQLite).
* Nie zbiera telemetrii, nie używa sieci w celach analitycznych.

## Zgłaszanie podatności

**Nie zakładaj publicznego issue dla podatności.** Użyj prywatnego zgłoszenia
GitHub: zakładka **Security → Report a vulnerability**
([formularz](../../security/advisories/new)). Pozwala to prowadzić dyskusję
bez upubliczniania szczegółów.

Odpowiadam w ciągu 7 dni. Jeśli zgłoszenie jest uzasadnione:

1. Przygotowuję poprawkę w prywatnej gałęzi.
2. Publikuję nową wersję w [Releases](../../releases) z opisem klasy problemu.
3. Wspólnie ustalamy, czy i jak ogłosić szczegóły (coordinated disclosure).

## Znane granice modelu zagrożeń

| Obszar | Rzeczywistość |
|---|---|
| `kill` / `nice` / affinity | Działają tylko na procesach, które możesz kontrolować. Jądro odmawia (`EPERM`) → komunikat w UI. Nie da się zabić procesu cudzego użytkownika bez polkit. |
| Jednostki systemd (system) | Wymagają autoryzacji polkit. Odmowa = czytelny błąd, nie cichy brak akcji. |
| Odinstalowywanie pakietów | Potwierdzenie w oknie dialogowym; operacja delegowana do menedżera pakietów. |
| Flatpak | Piaskownica **ogranicza** funkcjonalność (własna przestrzeń PID, brak dostępu do busa systemowego). Patrz [docs/BUILDING.md](docs/BUILDING.md). |
| Dziennik zdarzeń | `journalctl` bez uprawnień odczytuje tylko logi Twojej sesji — to celowe i zgodne z polityką dystrybucji. |

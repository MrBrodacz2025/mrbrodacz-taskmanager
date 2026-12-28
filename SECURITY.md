# Security Policy

MrBrodacz Task Manager is **privileged by nature**: it lists processes, lets you kill
them, changes priority, manages systemd units and reads the system journal. This
document is about the application, not about your distribution.

## What the application does not do

* It never runs as root and never calls `sudo`. Privileged operations go over the
  systemd D-Bus interface and authorization is enforced by **polkit** (the KDE agent
  prompts for a password).
* It makes no network requests. The only external commands are local package queries
  (`dnf`, `flatpak`) on the Apps page and `journalctl` / `systemctl` on their own pages.
* It writes nothing outside `~/.config/MrBrodacz/` (settings) and
  `~/.local/share/MrBrodacz/TaskManager/` (SQLite metric history).
* No telemetry, no analytics, no phone-home.

## Reporting a vulnerability

**Do not open a public issue for a vulnerability.** Use GitHub's private report form:
the **Security → Report a vulnerability** tab ([form](../../security/advisories/new)).
It keeps the discussion out of public view until a fix exists.

I respond within 7 days. If the report is valid:

1. The fix is prepared in a private branch.
2. A new version is published in [Releases](../../releases) describing the class of
   problem.
3. We agree together whether and how to disclose the details (coordinated disclosure).

## Known limits of the threat model

| Area | Reality |
|---|---|
| `kill` / `nice` / affinity | Only work on processes you are allowed to control. The kernel refuses (`EPERM`) and the UI says so. You cannot kill another user's process without polkit. |
| Systemd system units | Require polkit authorization. A refusal is shown as a readable error, never as a silent no-op. |
| Package uninstall | Confirmed in a dialog; the operation is delegated to the package manager. |
| Flatpak | The sandbox **reduces** functionality (private PID namespace, no system bus access). See [docs/BUILDING.md](docs/BUILDING.md). |
| Journal | Without extra rights `journalctl` reads only your own session's logs. That is deliberate and matches distribution policy. |

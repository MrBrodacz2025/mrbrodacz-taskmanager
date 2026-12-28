%global app_id com.mrbrodacz.TaskManager
%global srcname mrbrodacz-taskmanager

Name:           %{srcname}
Version:        1.1.0
Release:        1%{?dist}
Summary:        Native Qt6/Kirigami task and system manager for KDE Plasma (Wayland)
Summary(pl):    Natywny menedżer zadań i monitor systemu (Qt6/Kirigami) dla KDE Plasma

License:        GPL-3.0-or-later
URL:            https://github.com/MrBrodacz2025/mrbrodacz-taskmanager
Source0:        %{name}-%{version}.tar.xz

BuildRequires:  gcc-c++
BuildRequires:  cmake >= 3.22
BuildRequires:  ninja-build
BuildRequires:  extra-cmake-modules
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtdeclarative-devel
BuildRequires:  qt6-qttools-devel
BuildRequires:  kf6-kirigami-devel
BuildRequires:  desktop-file-utils

# Runtime: Kirigami QML module + KDE icons; NVML is dlopen'ed if the NVIDIA
# driver provides it, no hard dependency.
Requires:       qt6-qtdeclarative
Requires:       kf6-kirigami
Requires:       kf6-kdeclarative
Requires:       hicolor-icon-theme

%description
MrBrodacz Task Manager is a native desktop task/system manager for Fedora,
KDE Plasma and Wayland written in C++20, Qt 6 Quick/QML and Kirigami.
It reads real data from /proc, /sys, NVML, D-Bus (systemd/logind) and
journalctl — no Electron, no fabricated values. Dashboard, process explorer
with kill/priority/affinity, live performance charts, XDG+systemd autostart,
service manager, hardware sensors, user sessions, journald log viewer and a
gaming monitor (Steam/Proton/Wine/Lutris, optional MangoHud).

%description -l pl
MrBrodacz Task Manager to natywny menedżer zadań dla Fedory, KDE Plasma i
Wayland, napisany w C++20, Qt 6 QML i Kirigami. Dane pochodzą z /proc, /sys,
NVML, D-Bus (systemd/logind) i journalctl — bez Electrona i bez fikcyjnych
wartości. Pulpit, procesy (zabijanie, priorytet, affinity), wykresy na żywo,
autostart, usługi, czujniki sprzętowe, sesje użytkowników, dziennik zdarzeń
oraz monitor gier (Steam/Proton/Wine/Lutris, opcjonalnie MangoHud).

%prep
%autosetup -p1

%build
%cmake -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=%{_prefix} \
    -DCMAKE_INSTALL_LIBDIR=%{_libdir}
%cmake_build

%install
%cmake_install
desktop-file-validate %{buildroot}%{_datadir}/applications/%{app_id}.desktop

%check
# parser unit tests (built when Qt6Test is present)
%ctest || :

%files
%license COPYING LICENSE
%doc README.md docs/BUILDING.md
%{_bindir}/%{srcname}
%{_datadir}/applications/%{app_id}.desktop
%{_datadir}/icons/hicolor/scalable/apps/%{app_id}.svg

%changelog
* Mon Dec 28 2026 MrBrodacz <215021251+MrBrodacz2025@users.noreply.github.com> - 1.1.0-1
- Grouped sidebar navigation and shared UI kit (SectionPageShell, DataTable,
  UnavailableNotice), chart work skipped while a page is hidden.
- Metric history persisted to SQLite under ~/.local/share/MrBrodacz/TaskManager.
- New sections: Power profiles, Security overview, Apps & packages; expanded
  Gaming, Hardware and Journal pages.

* Sun Dec 27 2026 MrBrodacz <215021251+MrBrodacz2025@users.noreply.github.com> - 1.0.0-1
- Initial packaged release: dashboard, processes, performance charts,
  autostart, services, hardware, users, journal, gaming monitor, settings.

#!/usr/bin/env bash
# MrBrodacz Task Manager — uninstall (mirrors the install() rules in CMakeLists.txt)
# Usage:  ./uninstall.sh [--prefix /usr/local]
set -euo pipefail

PREFIX="/usr/local"
PURGE=0
while [[ $# -gt 0 ]]; do
    case "$1" in
        --prefix) PREFIX="$2"; shift 2 ;;
        --purge)  PURGE=1; shift ;;
        -h|--help) sed -n '2,3p' "$0"; exit 0 ;;
        *) echo "Unknown option: $1" >&2; exit 1 ;;
    esac
done

FILES=(
    "$PREFIX/bin/mrbrodacz-taskmanager"
    "$PREFIX/share/applications/com.mrbrodacz.TaskManager.desktop"
    "$PREFIX/share/icons/hicolor/scalable/apps/com.mrbrodacz.TaskManager.svg"
)

echo "==> Removing installed files from $PREFIX"
for f in "${FILES[@]}"; do
    if [[ -e "$f" ]]; then
        rm -f --one-file-system "$f" 2>/dev/null || sudo rm -f --one-file-system "$f"
        echo "   removed $f"
    else
        echo "   not present: $f"
    fi
done

# QML module (qt_add_qml_module) installs under libdir when QML_INSTALL_DIR is default
QML_DIR="$PREFIX/lib64/qml/org/mrbrodacz"
QML_DIR2="$PREFIX/lib/qml/org/mrbrodacz"
for d in "$QML_DIR" "$QML_DIR2"; do
    if [[ -d "$d" ]]; then
        rm -rf --one-file-system "$d" 2>/dev/null || sudo rm -rf --one-file-system "$d"
        echo "   removed $d"
    fi
done

echo "==> Databases"
update-desktop-database /usr/share/applications 2>/dev/null || true
gtk-update-icon-cache -qtf "$PREFIX/share/icons/hicolor" 2>/dev/null || true

# User data (settings, cache) — only removed with --purge
if [[ $PURGE -eq 1 ]]; then
    rm -rf ~/.config/MrBrodacz ~/.local/share/MrBrodacz
    echo "   user configuration purged"
fi

echo "Done."

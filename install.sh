#!/usr/bin/env bash
# MrBrodacz Task Manager — Fedora build & install script
# Usage:  ./install.sh [--prefix /usr/local] [--no-deps] [--jobs N]
set -euo pipefail

PREFIX="/usr/local"
JOBS="$(nproc)"
INSTALL_DEPS=1

while [[ $# -gt 0 ]]; do
    case "$1" in
        --prefix) PREFIX="$2"; shift 2 ;;
        --jobs)   JOBS="$2"; shift 2 ;;
        --no-deps) INSTALL_DEPS=0; shift ;;
        -h|--help) sed -n '2,4p' "$0"; exit 0 ;;
        *) echo "Unknown option: $1" >&2; exit 1 ;;
    esac
done

cd "$(dirname "$0")"
SRC="$PWD"
BUILD="$SRC/build"

DEPS=(gcc-c++ cmake ninja-build extra-cmake-modules
      qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qttools-devel qt6-linguist
      kf6-kirigami-devel desktop-file-utils)

if [[ $INSTALL_DEPS -eq 1 ]]; then
    echo "==> Installing build dependencies (dnf)"
    if ! sudo dnf install -y "${DEPS[@]}"; then
        echo "Dependency install failed — re-run with sudo or use --no-deps" >&2
        exit 1
    fi
fi

echo "==> Configuring (Release, prefix=$PREFIX)"
cmake -S "$SRC" -B "$BUILD" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$PREFIX"

echo "==> Building (-j$JOBS)"
cmake --build "$BUILD" -j "$JOBS"

echo "==> Running unit tests"
if [[ -x "$BUILD/tests/tst_parsers" ]]; then
    "$BUILD/tests/tst_parsers"
else
    echo "   (Qt6Test missing — tests skipped)"
fi

echo "==> Installing to $PREFIX (may ask for sudo)"
if touch "$PREFIX/bin/.__wtest" 2>/dev/null; then
    rm -f "$PREFIX/bin/.__wtest"
    cmake --install "$BUILD"
else
    sudo cmake --install "$BUILD"
fi

echo "==> Refreshing desktop databases"
sudo update-desktop-database /usr/share/applications 2>/dev/null || true
gtk-update-icon-cache -qtf "$PREFIX/share/icons/hicolor" 2>/dev/null || true

echo
echo "Done. Launch with:  mrbrodacz-taskmanager"
echo "Uninstall with:     ./uninstall.sh --prefix $PREFIX"

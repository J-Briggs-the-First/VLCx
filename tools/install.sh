#!/usr/bin/env bash
# Build VLCx in release mode and install it as a normal desktop app (see INSTALL.md).
#
#   tools/install.sh                  install for you, in ~/.local (no sudo)
#   tools/install.sh --system         install for everyone, in /usr/local (asks for sudo)
#   tools/install.sh --prefix DIR     install somewhere else
#   tools/install.sh --uninstall      remove what an earlier install put there (add --system if used)
#   tools/install.sh --check          only check that the needed packages are installed
#
# After installing, VLCx is in your applications menu, `vlcx` runs it from a terminal, and file
# managers offer it under "Open with". Nothing in your settings, library or VLC install is touched.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/build-release"
PREFIX="$HOME/.local"
SUDO=""
ACTION="install"

while [ $# -gt 0 ]; do
    case "$1" in
        --system) PREFIX="/usr/local"; SUDO="sudo" ;;
        --prefix) PREFIX="$(realpath -m "$2")"; shift ;;
        --uninstall) ACTION="uninstall" ;;
        --check) ACTION="check" ;;
        -h|--help) sed -n '2,12p' "$0"; exit 0 ;;
        *) echo "Unknown option: $1 (try --help)"; exit 2 ;;
    esac
    shift
done

refresh_caches() {
    # Menus and icon themes pick up new entries without logging out.
    command -v update-desktop-database >/dev/null && $SUDO update-desktop-database -q "$PREFIX/share/applications" 2>/dev/null || true
    if command -v gtk-update-icon-cache >/dev/null && [ -f "$PREFIX/share/icons/hicolor/index.theme" ]; then
        $SUDO gtk-update-icon-cache -q -t -f "$PREFIX/share/icons/hicolor" 2>/dev/null || true
    fi
    command -v kbuildsycoca6 >/dev/null && kbuildsycoca6 --noincremental >/dev/null 2>&1 || true
}

check_packages() {
    # Ubuntu / Debian package names (README "Build and run"); other distributions: see INSTALL.md.
    local build=(build-essential cmake ninja-build pkg-config qt6-base-dev qt6-declarative-dev libvlc-dev)
    local run=(libqt6sql6-sqlite qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts
               qml6-module-qtquick-window qml6-module-qtquick-templates qml6-module-qtqml-workerscript
               qml6-module-qtquick-dialogs qml6-module-qtquick-shapes vlc-plugin-base vlc-plugin-video-output)
    if ! command -v dpkg-query >/dev/null; then
        echo "Not a Debian/Ubuntu system: install the equivalents listed in INSTALL.md, then run this again."
        return 0
    fi
    local missing=()
    for p in "${build[@]}" "${run[@]}"; do
        dpkg-query -W -f='${Status}' "$p" 2>/dev/null | grep -q "install ok installed" || missing+=("$p")
    done
    if [ ${#missing[@]} -gt 0 ]; then
        echo "Missing packages: ${missing[*]}"
        echo "Install them with:"
        echo "  sudo apt-get install ${missing[*]}"
        return 1
    fi
    echo "All needed packages are installed."
}

case "$ACTION" in
check)
    check_packages
    ;;
uninstall)
    MANIFEST="$BUILD/install_manifest.txt"
    if [ ! -f "$MANIFEST" ]; then
        echo "No record of an install from this folder ($MANIFEST)."
        echo "Remove by hand: $PREFIX/bin/vlcx, $PREFIX/share/applications/org.vlcx.VLCx.desktop,"
        echo "$PREFIX/share/metainfo/org.vlcx.VLCx.metainfo.xml, $PREFIX/share/icons/hicolor/*/apps/org.vlcx.VLCx*"
        exit 1
    fi
    echo "== Removing VLCx from $PREFIX"
    while IFS= read -r f; do
        case "$f" in "$PREFIX"/*) $SUDO rm -f -- "$f" ;; esac   # only files under the chosen prefix
    done < "$MANIFEST"
    $SUDO rm -rf -- "$PREFIX/share/doc/VLCx"
    refresh_caches
    echo "Done. Your settings and library (~/.config/VLCx, ~/.local/share/VLCx) were kept; delete them to start fresh."
    ;;
install)
    check_packages || exit 1
    echo "== Building (release) in $BUILD"
    cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DVLCX_BUILD_TESTS=OFF \
          -DCMAKE_INSTALL_PREFIX="$PREFIX" >/dev/null
    cmake --build "$BUILD"
    echo "== Installing to $PREFIX"
    $SUDO cmake --install "$BUILD" >/dev/null
    echo "   $PREFIX/bin/vlcx"
    echo "   $PREFIX/share/applications/org.vlcx.VLCx.desktop (menu entry, Open with)"
    echo "   $PREFIX/share/icons/hicolor/…/org.vlcx.VLCx (icons), metainfo, docs"
    refresh_caches
    echo
    echo "VLCx is installed. Open it from your applications menu, or run: vlcx"
    case ":$PATH:" in
        *":$PREFIX/bin:"*) ;;
        *) echo "Note: $PREFIX/bin is not on your PATH. Add it (e.g. in ~/.profile) or run $PREFIX/bin/vlcx" ;;
    esac
    ;;
esac

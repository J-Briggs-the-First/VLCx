#!/usr/bin/env bash
# Package VLCx as an AppImage: one file that runs on most Linux distributions without installing
# (INSTALL.md → "Portable AppImage").
#
#   tools/package-appimage.sh            → dist/VLCx-<version>-x86_64.AppImage
#
# Needs, on PATH (not downloaded by this script; see INSTALL.md for where to get them):
#   linuxdeploy-x86_64.AppImage          (or `linuxdeploy`)
#   linuxdeploy-plugin-qt-x86_64.AppImage (or `linuxdeploy-plugin-qt`)
# Build it on the oldest distribution you want to support: the AppImage needs a glibc at least as new
# as the one it was built with. Ubuntu 24.04 → runs on 2024-and-later distributions.
#
# Inside: the vlcx binary, Qt and the QML modules it imports, libVLC and VLC's plugins (with their
# libraries). VLC's plugins are found through VLC_PLUGIN_PATH, set by an AppRun hook.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/build-appimage"
APPDIR="$BUILD/AppDir"
DIST="$ROOT/dist"
VERSION="$(sed -n 's/^    VERSION \([0-9.]*\)$/\1/p' "$ROOT/CMakeLists.txt" | head -1)"

find_tool() {
    for name in "$@"; do
        if command -v "$name" >/dev/null; then command -v "$name"; return 0; fi
    done
    return 1
}
LINUXDEPLOY="$(find_tool linuxdeploy-x86_64.AppImage linuxdeploy)" || {
    echo "linuxdeploy was not found on PATH. See INSTALL.md → Portable AppImage."; exit 1; }
find_tool linuxdeploy-plugin-qt-x86_64.AppImage linuxdeploy-plugin-qt >/dev/null || {
    echo "linuxdeploy-plugin-qt was not found on PATH. See INSTALL.md → Portable AppImage."; exit 1; }

VLC_LIBDIR="$(pkg-config --variable=libdir libvlc)"
VLC_PLUGINS="$VLC_LIBDIR/vlc/plugins"
[ -d "$VLC_PLUGINS" ] || { echo "VLC plugins not found in $VLC_PLUGINS (install vlc-plugin-base)."; exit 1; }

echo "== Building VLCx $VERSION"
rm -rf "$APPDIR"
cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DVLCX_BUILD_TESTS=OFF -DCMAKE_INSTALL_PREFIX=/usr >/dev/null
cmake --build "$BUILD"
DESTDIR="$APPDIR" cmake --install "$BUILD" >/dev/null

echo "== Adding VLC's plugins"
mkdir -p "$APPDIR/usr/lib/vlc"
cp -a "$VLC_PLUGINS" "$APPDIR/usr/lib/vlc/"
# Plugins the Qt-free VLCx never loads (VLC's own interfaces, skins, desktop notifications).
rm -rf "$APPDIR/usr/lib/vlc/plugins/gui" "$APPDIR/usr/lib/vlc/plugins/control"
mkdir -p "$APPDIR/apprun-hooks"
cat > "$APPDIR/apprun-hooks/vlcx-vlc-plugins.sh" <<'HOOK'
# Use the bundled VLC plugins, never the host's (they may be another VLC version).
export VLC_PLUGIN_PATH="$APPDIR/usr/lib/vlc/plugins"
HOOK
# A fresh plugin cache makes the first start fast.
if [ -x "$VLC_LIBDIR/vlc/vlc-cache-gen" ]; then
    "$VLC_LIBDIR/vlc/vlc-cache-gen" "$APPDIR/usr/lib/vlc/plugins" || true
fi

echo "== Bundling libraries"
export QML_SOURCES_PATHS="$ROOT/qml"         # linuxdeploy-plugin-qt scans these for QML imports
# X11 (xcb) is bundled by default; add Wayland when the host's Qt has it (qt6-wayland).
if ls "$(qtpaths6 --query QT_INSTALL_PLUGINS 2>/dev/null || echo /nonexistent)"/platforms/libqwayland-egl.so >/dev/null 2>&1; then
    export EXTRA_PLATFORM_PLUGINS="libqwayland-egl.so;libqwayland-generic.so"
fi
export OUTPUT="VLCx-$VERSION-x86_64.AppImage"
mkdir -p "$DIST"
cd "$DIST"
"$LINUXDEPLOY" --appdir "$APPDIR" \
    --desktop-file "$APPDIR/usr/share/applications/org.vlcx.VLCx.desktop" \
    --icon-file "$ROOT/resources/branding/hicolor/256x256/apps/vlcx.png" --icon-filename org.vlcx.VLCx \
    --deploy-deps-only "$APPDIR/usr/lib/vlc/plugins" \
    --plugin qt --output appimage
echo
echo "Done: $DIST/$OUTPUT"
echo "Run it with:  chmod +x \"$DIST/$OUTPUT\" && \"$DIST/$OUTPUT\""

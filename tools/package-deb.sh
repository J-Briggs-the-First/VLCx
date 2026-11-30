#!/usr/bin/env bash
# Build VLCx as an Ubuntu/Debian package (INSTALL.md → "Install the .deb"):
#
#   tools/package-deb.sh          → dist/vlcx_<version>_amd64.deb
#
# Then install it like any package (apt fetches what it needs):
#   sudo apt install ./dist/vlcx_<version>_amd64.deb
#
# Build on the Ubuntu release you target (24.04 → for 24.04 and later). Needs the build packages from
# INSTALL.md step 1 plus dpkg-dev (for the library dependencies).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/build-deb"
DIST="$ROOT/dist"
command -v dpkg-shlibdeps >/dev/null || { echo "Install dpkg-dev first: sudo apt-get install dpkg-dev"; exit 1; }

echo "== Building (release, installs to /usr)"
cmake -S "$ROOT" -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DVLCX_BUILD_TESTS=OFF -DCMAKE_INSTALL_PREFIX=/usr >/dev/null
cmake --build "$BUILD"
echo "== Packaging"
(cd "$BUILD" && cpack -G DEB -B "$DIST" >/dev/null)
rm -rf "$DIST/_CPack_Packages"
DEB="$(ls -t "$DIST"/vlcx_*.deb | head -1)"
echo
for f in Package Version Architecture Depends Recommends Installed-Size; do echo "$f: $(dpkg-deb --field "$DEB" "$f")"; done
echo
echo "Done: $DEB"
echo "Install it with:  sudo apt install $DEB"
echo "Remove it with:   sudo apt remove vlcx"

#!/usr/bin/env bash
# Gets libVLC for Android (INSTALL_ANDROID.md, step 3):
#
#   tools/fetch-libvlc-android.sh            → third_party/libvlc-android/
#
# It downloads VideoLAN's libvlc-all .aar (LGPL 2.1, about 80 MB) from Maven Central, keeps its native
# libraries (jni/<abi>/libvlc.so), and adds libVLC 3's C headers (include/vlc/*.h). The headers are the same
# on every system, so they are copied from this machine's libvlc-dev (sudo apt install libvlc-dev).
#
# Then build with -DVLC_ANDROID_DIR=$PWD/third_party/libvlc-android.
# LIBVLC_ANDROID_VERSION picks another 3.x release (4.x is VLC 4, which VLCx doesn't use yet).
set -euo pipefail

VERSION="${LIBVLC_ANDROID_VERSION:-3.7.8}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/third_party/libvlc-android"
URL="https://repo1.maven.org/maven2/org/videolan/android/libvlc-all/$VERSION/libvlc-all-$VERSION.aar"
HEADERS="${LIBVLC_HEADERS:-/usr/include/vlc}"

case "$VERSION" in 3.*) ;; *) echo "libvlc-all $VERSION is not libVLC 3; use a 3.x version"; exit 1 ;; esac
[ -f "$HEADERS/vlc.h" ] || { echo "No libVLC headers in $HEADERS: sudo apt install libvlc-dev (or set LIBVLC_HEADERS)"; exit 1; }
command -v unzip >/dev/null || { echo "Install unzip first: sudo apt install unzip"; exit 1; }

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
echo "== Downloading libvlc-all $VERSION"
curl -fL --progress-bar -o "$WORK/libvlc.aar" "$URL"
echo "== Unpacking"
mkdir -p "$WORK/aar"
unzip -q "$WORK/libvlc.aar" 'jni/*' -d "$WORK/aar"
ls "$WORK"/aar/jni/*/libvlc.so >/dev/null 2>&1 || { echo "No jni/<abi>/libvlc.so in the .aar; its layout has changed"; exit 1; }

rm -rf "$OUT"
mkdir -p "$OUT/include"
cp -r "$WORK/aar/jni" "$OUT/jni"
cp -r "$HEADERS" "$OUT/include/vlc"
cat > "$OUT/README.txt" <<TXT
libVLC $VERSION for Android, from $URL
(VideoLAN, LGPL 2.1: https://code.videolan.org/videolan/vlc-android).
Headers from $HEADERS (libVLC $(sed -n 's/.*LIBVLC_VERSION_MAJOR *(\([0-9]*\)).*/\1/p' "$HEADERS/libvlc_version.h" | head -1).x).
Made by tools/fetch-libvlc-android.sh; not kept in Git.
TXT
echo
echo "Done: $OUT"
for abi in "$OUT"/jni/*; do echo "  $(basename "$abi"): $(ls "$abi" | tr '\n' ' ')"; done
echo "Build with:  -DVLC_ANDROID_DIR=$OUT"

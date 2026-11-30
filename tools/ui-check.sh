#!/usr/bin/env bash
# VLCx UI check: builds a demo library, then drives the real app with real input events
# (tools/ui-check.vxs), checks its state and saves screenshots.
#
#   tools/ui-check.sh [screenshot-dir]        default: preview/screens (saved as JPEG there)
#
# Runs on a virtual X display (Xvfb) when available, otherwise offscreen. Nothing touches your own
# settings, library or speakers: config, data and cache go to a temporary folder, sound is off.
# Needs: ffmpeg; optional xvfb (sudo apt-get install xvfb) for the real X11 path.
set -euo pipefail

# Run on a private D-Bus session, so VLCx's desktop controls (MPRIS) never appear on your own desktop.
if [ -z "${VLCX_PRIVATE_BUS:-}" ] && command -v dbus-run-session >/dev/null; then
    VLCX_PRIVATE_BUS=1 exec dbus-run-session -- "$0" "$@"
fi

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$(realpath -m "${1:-$ROOT/preview/screens}")"
APP="$ROOT/build/vlcx"
WORK="$(mktemp -d -t vlcx-ui-check-XXXXXX)"
# Xvfb writes a shader cache into $WORK too: let it exit before removing the folder.
trap 'kill ${SPOTIFY_PID:-} 2>/dev/null || true; if [ -n "${XVFB_PID:-}" ]; then kill "$XVFB_PID" 2>/dev/null; wait "$XVFB_PID" 2>/dev/null; fi; rm -rf "$WORK"' EXIT
[ -x "$APP" ] || { echo "Build first: cmake --build build"; exit 1; }

export XDG_CONFIG_HOME="$WORK/config" XDG_DATA_HOME="$WORK/data" XDG_CACHE_HOME="$WORK/cache"
# Downloads (screenshots go to Downloads/screenshots) inside the work folder too, not yours.
mkdir -p "$XDG_CONFIG_HOME" "$WORK/Downloads"
echo "XDG_DOWNLOAD_DIR=\"$WORK/Downloads\"" > "$XDG_CONFIG_HOME/user-dirs.dirs"
export VLCX_VLC_ARGS="--aout=dummy"
DEMO="$WORK/demo"
S01="$DEMO/Videos/Shows/The Wand/S01"

echo "== Demo media"
mkdir -p "$DEMO/visualisations"
cp "$ROOT"/docs/visualisations/examples/* "$DEMO/visualisations/"   # an add-on visualisation (docs/visualisations.md)
mkdir -p "$S01" "$DEMO/Videos/Shows/The Wand/S02" "$DEMO/Videos/Films" "$DEMO/Music/Juxtopposed" "$DEMO/Music/Night Drive"
ff() { ffmpeg -loglevel error -y "$@"; }
i=0
for src in "testsrc2" "smptehdbars" "mandelbrot" "rgbtestsrc" "cellauto=rule=110" "life=mold=10:life_color=#D37918:death_color=#0E0E0E" "testsrc" "yuvtestsrc"; do
    i=$((i + 1))
    base="${src%%=*}"; opts="${src#"$base"}"; opts="${opts#=}"
    ff -f lavfi -i "$base=size=480x270:rate=25${opts:+:$opts}" -f lavfi -i "sine=frequency=$((200 + i * 40))" \
       -t 60 -c:v libx264 -preset ultrafast -pix_fmt yuv420p -c:a aac "$S01/The_Wand_S01E0$i.mp4" &
done
ff -f lavfi -i "gradients=size=480x270:rate=25" -t 60 -c:v libx264 -preset ultrafast -pix_fmt yuv420p \
   "$DEMO/Videos/Shows/The Wand/S02/The_Wand_S02E01.mp4" &
ff -f lavfi -i "mandelbrot=size=480x270:rate=25:start_scale=1" -t 60 -c:v libx264 -preset ultrafast -pix_fmt yuv420p \
   "$DEMO/Videos/Films/A Long Film.mp4" &
wait
for t in "Main Theme" "Night Mode" "Seek Bar Blues"; do
    ff -f lavfi -i "sine=frequency=330" -t 20 -c:a libmp3lame -metadata title="$t" -metadata artist=Juxtopposed \
       -metadata album="Redesign OST" -metadata genre=Soundtrack -metadata date=2025 "$DEMO/Music/Juxtopposed/$t.mp3"
done
ff -f lavfi -i "gradients=size=600x600:c0=0xD37918:c1=0x6631B5:c2=0x134396:type=radial" -frames:v 1 "$WORK/cover.png"
n=0
for t in "Highway" "Neon Rain" "Last Exit"; do
    n=$((n + 1))
    # A tone that swells and fades, so the seek-bar waveform has a shape.
    ff -f lavfi -i "aevalsrc=0.9*sin(2*PI*$((300 + n * 50))*t)*(0.15+0.85*abs(sin(0.$((5 + n))*t))*abs(sin(5*t))):s=44100" \
       -t 30 -c:a libmp3lame "$WORK/tmp.mp3"
    ff -i "$WORK/tmp.mp3" -i "$WORK/cover.png" -map 0 -map 1 -c copy -id3v2_version 3 -metadata title="$t" \
       -metadata artist="The Seek Bars" -metadata album="Night Drive" -metadata genre=Synthwave -metadata track=$n \
       -metadata date=2026 -metadata:s:v comment="Cover (front)" "$DEMO/Music/Night Drive/0$n $t.mp3"
done
printf '1\n00:00:00,000 --> 00:00:30,000\nHello from the English track\n' > "$WORK/en.srt"
printf '1\n00:00:00,000 --> 00:00:30,000\nHola desde la pista en español\n' > "$WORK/es.srt"
ff -f lavfi -i testsrc2=size=1280x720:rate=30 -f lavfi -i sine=frequency=440 -f lavfi -i sine=frequency=660 \
   -i "$WORK/en.srt" -i "$WORK/es.srt" -t 30 -map 0:v -map 1:a -map 2:a -map 3 -map 4 -c:v libx264 -preset veryfast \
   -pix_fmt yuv420p -c:a aac -c:s srt -metadata:s:a:0 language=eng -metadata:s:a:0 title=Stereo \
   -metadata:s:a:1 language=fre -metadata:s:a:1 title=Commentary -metadata:s:s:0 language=eng \
   -metadata:s:s:1 language=spa "$DEMO/multi.mkv"
# Phase 6: the same clip with chapters, and a subtitle file beside it with a line every few seconds.
printf ';FFMETADATA1\n[CHAPTER]\nTIMEBASE=1/1000\nSTART=0\nEND=8000\ntitle=Cold open\n[CHAPTER]\nTIMEBASE=1/1000\nSTART=8000\nEND=19000\ntitle=The redesign\n[CHAPTER]\nTIMEBASE=1/1000\nSTART=19000\nEND=30000\ntitle=Credits\n' > "$WORK/chapters.txt"
# Its sound comes in bursts exactly where the subtitle lines are, so the timeline shows them lining up.
ff -f lavfi -i testsrc2=size=1280x720:rate=30 \
   -f lavfi -i "aevalsrc=0.8*sin(2*PI*220*t)*(0.06+0.94*gte(t\,0.6)*lt(mod(t-0.6\,2.9)\,2.1)):s=44100" \
   -i "$WORK/chapters.txt" -map 0:v -map 1:a -map_chapters 2 -t 30 -c:v libx264 -preset veryfast -pix_fmt yuv420p \
   -c:a aac "$DEMO/redesign.mkv"
python3 -I - "$DEMO/redesign.en.srt" <<'PY'
import sys
lines = ["Twenty-five years of VLC.", "Everyone knows the cone.", "But where is that setting?", "Let's make it findable.",
         "Play stays on the left.", "The seek bar gets thicker.", "Subtitles in a sidebar.", "Drag the timeline to sync.",
         "Bookmarks with Ctrl+B.", "That's the redesign."]
def t(ms): return "%02d:%02d:%02d,%03d" % (ms // 3600000, ms // 60000 % 60, ms // 1000 % 60, ms % 1000)
with open(sys.argv[1], "w") as f:
    for i, text in enumerate(lines):
        start = 600 + i * 2900
        f.write("%d\n%s --> %s\n%s\n\n" % (i + 1, t(start), t(start + 2100), text))
PY

echo "== Fake Spotify (tools/fake-spotify.py; nothing reaches the real service)"
python3 -I "$ROOT/tools/fake-spotify.py" 0 > "$WORK/fake-spotify.out" 2>&1 & SPOTIFY_PID=$!
for _ in $(seq 50); do grep -q ready "$WORK/fake-spotify.out" 2>/dev/null && break; sleep 0.1; done
SPOTIFY_PORT="$(awk '/ready/{print $2}' "$WORK/fake-spotify.out")"
export VLCX_SPOTIFY_ACCOUNTS="http://127.0.0.1:$SPOTIFY_PORT" VLCX_SPOTIFY_API="http://127.0.0.1:$SPOTIFY_PORT/v1" VLCX_SPOTIFY_AUTOLOGIN=1

echo "== Display"
if command -v Xvfb >/dev/null; then
    DISP=:$((90 + RANDOM % 9))
    Xvfb "$DISP" -screen 0 1280x720x24 -nolisten tcp >/dev/null 2>&1 & XVFB_PID=$!
    sleep 1
    export DISPLAY="$DISP" QT_QPA_PLATFORM=xcb
    echo "Xvfb $DISP (X11, GPU-path rendering via Mesa)"
else
    export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software
    echo "offscreen (install xvfb for the X11 path)"
fi

echo "== Library and watch history"
# Three episodes watched to the end; E04 and the film left at about 43 s ("Continue watching").
VLCX_MEDIA_OPTS=":start-time=57" "$APP" --add-to-library "$DEMO/Videos" "$S01/The_Wand_S01E01.mp4" \
    "$S01/The_Wand_S01E02.mp4" "$S01/The_Wand_S01E03.mp4" --quit-after 14000 >/dev/null 2>&1 || true
"$APP" --add-to-library "$DEMO/Music" --music --quit-after 4000 >/dev/null 2>&1 || true
VLCX_MEDIA_OPTS=":start-time=40" "$APP" "$DEMO/Videos/Films/A Long Film.mp4" --quit-after 3000 >/dev/null 2>&1 || true
VLCX_MEDIA_OPTS=":start-time=40" "$APP" "$S01/The_Wand_S01E04.mp4" --quit-after 3000 >/dev/null 2>&1 || true

echo "== UI check"
mkdir -p "$OUT"
set +e
FORMAT=png
[ "$OUT" = "$ROOT/preview/screens" ] && FORMAT=jpg   # the committed gallery stays small
"$APP" --ui-script "$ROOT/tools/ui-check.vxs" --ui-out "$OUT" --ui-demo "$DEMO" --ui-format "$FORMAT" 2>&1 \
    | grep -E '^(ui-script|vlcx):|\.qml:'
status=${PIPESTATUS[0]}
set -e
echo "== Screenshots in $OUT"
exit "$status"

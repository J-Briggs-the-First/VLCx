# 2026-11-29 — Player skeleton

This is the first runnable VLCx on Linux: a Qt Quick window that plays media through libVLC with the redesigned control bar from `assets/Player.png`. Video is drawn inside the Qt Quick scene, so the auto-hiding bars and the OSD float over it on X11 (and, by design, Wayland). Unbuilt features have visible placeholder buttons so the layout already matches the design.

## Added

- **Build:** `CMakeLists.txt` (Qt 6.4 `qt_add_qml_module`, libVLC via pkg-config), `tests/CMakeLists.txt`.
- **Engine** (`src/engine/`, the only place that includes `<vlc/vlc.h>`):
  - `VlcPlayer`: libVLC instance and player, an in-memory queue (open, enqueue, next, previous, auto-advance), play/pause/stop/seek/jump, volume 0–125 % and mute, title and folder name, error reporting. libVLC events are forwarded to the GUI thread with queued invocations guarded by `QPointer`.
  - `VideoSurface`: a `QQuickItem` that uses libVLC 3's `vmem` callbacks (RV32). It copies frames under a mutex and uploads them through `QSGImageNode`, crops decoder padding using `libvlc_video_get_size`, applies the track's sample aspect ratio, and letterboxes.
- **UI** (`qml/`):
  - `Theme.qml`: design-token singleton, with Dark and Light themes and 9 accents.
  - `Icons.qml` + `controls/Icon.qml`: an original 20×20 vector icon set drawn with Qt Quick Shapes.
  - `controls/`:
    - `ControlBar` with `PlayButton` (light rounded rectangle on the left), `SeekBar` (12 px thick, drag to seek, hover time), and `ConeVolume` (traffic-cone volume with a band and a 100 % mark);
    - `TopBar` (folder › title, fullscreen top-right);
    - `Osd` (action plus shortcut);
    - `EmptyState`.
  - `Main.qml`:
    - auto-hide after 2 s while playing, Hide UI (Ctrl+\\), fullscreen (F, double-click, Esc);
    - drag-and-drop, Ctrl+O file dialog, mouse-wheel volume;
    - all VLC default hotkeys listed in guardrails/04 as done.
- **Dev options:** `--grab <png> --grab-after <ms>` (window screenshot), `--paused`, `--quit-after <ms>` (fails on QML warnings), and the `VLCX_VLC_ARGS` and `VLCX_MEDIA_OPTS` environment variables.
- **Tests:**
  - `tst_timeformat`: HH:MM:SS formatting, including the Figma values 00:02:10 and 00:25:40.
  - `qml_smoke`: the app starts offscreen and has zero QML warnings.

## Fixed

- **No picture on Ubuntu 24.04.** libVLC 3.0.20 hands VAAPI surfaces (`VAOP`) to the frame callbacks even with `--avcodec-hw=none`. The copy-back converter is in `vlc-plugin-video-output`, which is now a documented required package (README, guardrails/05 rule 8).
- **Slightly squeezed picture** (1248 px instead of 1280 px wide). The decoder's padded buffer (1280×736) was being shown; the frame is now cropped to libVLC's visible size.
- **Qt 6.4 compatibility.** `font.features` (Qt 6.6+) was removed. `formatTime` is now called through the player instance, because static invokables are not reachable through a non-singleton type name in QML.

## Notes

- **Verified:**
  - build with no compiler warnings;
  - `ctest` passes 2/2;
  - offscreen screenshot and a real X11 screenshot (GPU path) of a 1280×720 test clip: the picture fills the full width and colours match an ffmpeg reference frame.
- **Not yet verified:** Wayland sessions; hotkeys, hover and auto-hide driven by real input (they are implemented but were checked only by code review and the QML smoke test); 4K performance of the CPU frame copy.
- **Known limitations:**
  - Each frame is copied once on the CPU and uploaded as a new texture. This is fine for 1080p; 4K efficiency waits for the libVLC 4 GPU path.
  - The queue is in memory only.
  - The subtitle, audio, settings, queue and "⋯" buttons are placeholders that show a "coming soon" OSD.

## Files

`CMakeLists.txt`, `src/main.cpp`, `src/engine/VlcPlayer.{h,cpp}`, `src/engine/VideoSurface.{h,cpp}`, `src/util/TimeFormat.h`, `qml/Main.qml`, `qml/Theme.qml`, `qml/Icons.qml`, `qml/controls/*.qml`, `tests/CMakeLists.txt`, `tests/tst_timeformat.cpp`, `guardrails/02,03,05` (synced to the implementation)

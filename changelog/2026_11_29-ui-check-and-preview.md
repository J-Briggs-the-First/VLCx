# 2026-11-29 — UI check with real input, progress preview, two fixes

A check of the whole app with **real keyboard and mouse input**, plus a screenshot gallery in [`preview/`](../preview/README.md). It found two UI bugs, now fixed. Version 0.6.1.

## Added

- **`vlcx --ui-script <file>`** (`src/dev/UiScript.{h,cpp}`) runs a small script of input steps against the real app and quits, with exit code 1 on any failure or QML warning.
  - **Input** goes through Qt's own input path (QTest), so shortcuts, QML handlers, menus, hover and drags behave as with a real mouse and keyboard.
  - **Commands:** `key`, `type`, `click`, `rclick`, `dclick`, `move`, `drag`, `wait`, `open`, `eval`, `shot` and `expect <QML expression>`.
  - **Options:** `--ui-out`, `--ui-demo` and `--ui-format png|jpg`.
  - It activates the window first, because without a window manager (Xvfb, CI) nothing else does and shortcuts would be ignored.
- **`tools/ui-check.vxs`:** 41 checks across 9 areas.
  - **Player:** resume prompt and hotkeys.
  - **Tracks and menus:** popup, Esc, B, right-click menu and hover submenu.
  - **View:** fullscreen and Hide UI.
  - **Media sidebar:** tabs, Vivid look, subtitle delay keys.
  - **Queue:** drag to reorder.
  - **Library:** browse to a season, play an episode, season queued.
  - **Compact folder panel.**
  - **Menus and dialogs:** "⋯" menu, Network and Convert dialogs.
  - **Music and network:** now playing, Albums, Network page.
- **`tools/ui-check.sh`:**
  - generates the demo media with ffmpeg (episodes, a film, a multi-track clip, tagged MP3s with cover art);
  - builds an isolated library and watch history (temporary XDG folders, sound off);
  - runs the check on Xvfb when installed (X11 with GPU-path rendering), otherwise offscreen;
  - writes the screenshots.
- **`preview/README.md`:** the status (working, built but not checked against real hardware, not built yet), the bugs this check found, and a 25-screenshot gallery (`preview/screens/*.jpg`, 3.6 MB).
- **README:** a UI-check section and the new options.

## Fixed

- **Opening media left the library in front.** If the library was open, opening a file by Ctrl+O, a drop, the Network dialog or the command line started playback behind it. `VlcPlayer` now emits `queueReplaced` when new media replaces the queue, and Main closes the library on it. An episode advancing on its own still leaves the library open, as you'd expect while browsing.
- **Esc didn't close the track popup, and hotkeys stopped while it was open.** Qt Quick pauses window shortcuts while a popup is open, and the popup didn't take focus, so nothing could see Esc. The popup now takes focus, so Esc closes it. Main's Esc shortcut also closes it first, before the library, panel and fullscreen.

## Notes

- **Verified:**
  - `tools/ui-check.sh` passes 41/41 on Xvfb with no QML warnings, run from scratch;
  - `ctest` still passes 5/5.
- **Offscreen limit:** synthetic hover doesn't open menu submenus offscreen, though it does on X11. Real X11 input via xdotool confirmed the submenu opens on hover, which is why the script prefers Xvfb.
- **Not covered:** real UPnP/SMB servers, a webcam, sound output, file-manager drops, the system file pickers, Wayland and 4K performance (listed in `preview/README.md`).

## Files

- **Code:** `src/dev/UiScript.{h,cpp}` (new), `src/main.cpp`, `src/engine/VlcPlayer.{h,cpp}`
- **QML:** `qml/Main.qml`, `qml/controls/TrackPopup.qml`
- **Tools and preview:** `tools/ui-check.{sh,vxs}` (new), `preview/` (new)
- **Build and docs:** `CMakeLists.txt`, `README.md`

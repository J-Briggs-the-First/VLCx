# 2026-11-29 — Menus and media dialogs (roadmap phase 2)

VLC's duplicate menu bar is gone (brief §3). It is replaced by a cleaned-up **right-click menu**, laid out like `right-click menu.png`, and a single **"⋯" menu**. VLC's all-in-one *Open Media* window becomes separate small dialogs (brief §7): network stream, capture device, convert / save, and stream to network. Folder, clipboard and recent-media routes were added too. The engine gained the features those menus expose: speed, loop and shuffle, stereo mode, aspect ratio, crop and fill, snapshots, folder scanning and playlist expansion. Version 0.3.0.

## Added

- **Engine (`VlcPlayer`):**
  - `rate` with VLC-like steps and `faster()` / `slower()`;
  - `loopMode` (off / all / one) and `shuffle`; the end of an item now follows them;
  - `stereoMode`;
  - `openFolder()`: recursive, media files only, natural order ("Episode 2" before "Episode 10");
  - `openWithOptions()`, which gives a queue entry its own title and libVLC options;
  - `currentUrl`;
  - `recentMedia` (15 entries in QSettings, clearable).

  **Playlist expansion:** when an M3U, PLS or XSPF file or URL "ends", its entries replace it in the queue, keeping their `#EXTINF` titles.

  The queue is now a list of entries holding URL, title and options, rather than parallel lists.
- **Engine (`VideoSurface`):**
  - `aspectRatio`, `crop` and `fill`, all applied in the scene graph;
  - `saveSnapshot()`, which writes what the viewer sees (aspect and crop applied) as a PNG in Pictures/VLCx.

  The geometry is a pure, unit-tested `place()` function.
- **Engine (`MediaConverter`, new):** convert and stream on a separate libVLC instance through stream output (sout). It has 5 conversion profiles (MP4 H.264+AAC, MKV H.265+AAC, MP3, FLAC, Ogg Vorbis) and an HTTP MPEG-TS stream, either re-encoded to H.264/AAC or sent as-is. It reports progress, errors and completion.
- **`AppUtils` (new QML singleton):** clipboard text; link/path detection; V4L2 capture devices; LAN address; suggested output file names; snapshot folder; path↔URL helpers.
- **UI, menus (`qml/menus/`):**
  - `VMenu`, `VMenuItem` (two-tone icon, label, shortcut or ›, accent tick) and `VMenuSeparator`;
  - `ChoiceMenu`: model-driven sub-menus for tracks, devices, speeds, ratios and recent items;
  - `OpenMediaMenu`, `MoreMenu` and `PlayerContextMenu`.
- **UI, dialogs (`qml/dialogs/`):**
  - `VDialog` shell;
  - `NetworkDialog`, prefilled from the clipboard;
  - `CaptureDialog`, with an optional microphone;
  - `ConvertDialog`, with convert and stream modes, a progress bar, *Play result*, and the stream address shown for other devices;
  - `AboutDialog`, carrying the CC BY attribution and the VideoLAN non-affiliation line required by guardrails/07.
- **UI, form controls (`qml/controls/`):** `VButton`, `VTextField`, `VComboBox` and `VToggle`, the square ON/OFF toggle from `Settings - global.png`.
- **Icons:** 21 new ones (stop, record, playback, loop, shuffle, snapshot, aspect, crop, speed, network, capture, clipboard, recent, convert, stream, info, keyboard, …). `Icon` gained `accentColor` for two-tone rendering.
- **Hotkeys (VLC defaults):**
  - `+` / `-` / `=` for speed;
  - A and C for aspect ratio and crop;
  - Shift+S for a snapshot;
  - L and R for loop mode and shuffle;
  - Ctrl+F, Ctrl+N, Ctrl+C, Ctrl+V, Ctrl+R and Ctrl+S for VLC's Media-menu entries;
  - the Menu key and Shift+F10 for the right-click menu.
- **Dev option:** `--panel` now also opens `context`, `more`, `network`, `capture`, `convert`, `stream`, `about` and `snapshot`.
- **Tests:**
  - `tst_units` (new): geometry (fit, letterbox, anamorphic PAL, aspect override, crop, fill), ratio parsing, link detection, output names, sout chains, media-file detection.
  - `tst_vlcplayer` additions: speed steps; loop one and loop all on a 1.5 s clip; shuffle limits; folder open with natural order; M3U expansion with titles; recent media persistence; real MP4 and MP3 conversions verified with `ffprobe`; HTTP stream read back over a TCP socket; bad-input rejection.

## Changed

- The top bar's "⋯" button opens the new menu, and right-clicking the video opens the context menu. Both keep the bars visible while open.
- `guardrails/02-feature-parity.md`:
  - **done:** 13 rows (open routes, stop/prev/next, speed, loop/random, snapshot, stereo, aspect/crop, playlists, convert, stream, hide UI, recent media, menu bar);
  - **new rows:** disc, casting and zoom (planned);
  - **blocked:** record (libVLC 3 has no recording API).
- `guardrails/04-interaction-and-controls.md`: new hotkeys marked ✓; sections added for the right-click menu's contents, the "⋯" menu and dialogs.
- `guardrails/05-architecture.md`: layout and persistence notes.
- README: status, features, keyboard table, test description, `--panel`, layout, roadmap phase 2 marked done.

## Fixed

- **Repeated URLs in a playlist.** Two playlist entries with the same URL could show the wrong title, because titles were keyed by URL. They are now stored per queue entry; the integration test found this.
- **Paths in convert and stream.** These build file URLs in C++ (`AppUtils.localFileUrl`), not by string concatenation, so paths containing `#`, `%` or spaces work.

## Notes

- **Verified:**
  - `ctest` passes 4/4, with 13/13 integration cases and none skipped;
  - zero QML warnings on start;
  - offscreen screenshots of both menus and all five dialogs;
  - a snapshot with a 1:1 crop produced a centred 720×720 PNG, including the rendered subtitle. It was written to an isolated `XDG_CONFIG_HOME`, not your Pictures folder.
- **Not verified with real input:**
  - hovering sub-menus open and choosing items;
  - typing in dialogs;
  - the file and folder pickers;
  - a real webcam (none detected on this machine);
  - streaming to another device on the LAN (the stream was read back locally only).
- **VLC shortcut note:** Ctrl+C opens the capture device and Ctrl+V opens from the clipboard, as in VLC. Inside a text field they still copy and paste.
- **Privacy:** recent media is stored locally only, and *Recent media → Clear* empties it. An off switch arrives with Settings → Privacy (phase 5).

## Files

- **Engine:** `src/engine/VlcPlayer.{h,cpp}`, `src/engine/VideoSurface.{h,cpp}`, `src/engine/MediaConverter.{h,cpp}` (new), `src/AppUtils.{h,cpp}` (new), `src/main.cpp`
- **QML:**
  - `qml/Main.qml`, `qml/Icons.qml`;
  - `qml/controls/{Icon,VButton,VTextField,VComboBox,VToggle}.qml`;
  - `qml/menus/*.qml` (new);
  - `qml/dialogs/*.qml` (new).
- **Build and tests:** `CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/tst_units.cpp` (new), `tests/tst_vlcplayer.cpp`
- **Docs:** `README.md`, `guardrails/02,04,05`

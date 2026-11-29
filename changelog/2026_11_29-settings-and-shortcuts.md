# 2026-11-29 — Settings window, keyboard shortcuts, privacy switches (roadmap phase 5)

This covers brief §9. VLC's Preferences (simple and "All") and its Hotkeys page become:

- a **Settings window** with VLC's 13 categories, written in words;
- a **Keyboard shortcuts** dialog where every key can be changed.

Every setting has an ⓘ that explains it. Each page shows its basics first, with *Advanced options* below. When a setting doesn't apply right away, the row says when it will: on the next item, when VLCx next starts, or after playback restarts briefly at the same place.

Version 0.7.0.

## Added

### Engine

- **`AppSettings`** (new, `src/settings/`): the single settings facade (guardrails/05 rule 6).
  - A schema of 50 settings in 13 categories, grouped App / Media / System. Each entry carries its key, page, section, label, description, type (switch, choice, number with unit and range, text, folder, accent, action, folder list, shortcuts, modules), default, *advanced* flag and when it applies.
  - Values are validated against the schema and saved in QSettings (`settings/<key>`). QML binds to them live through `AppSettings.values.<key>`, and window and subtitle-style state are kept under `state/`.
  - **`search()`** looks through labels, descriptions, section names, choice names and the page name.
  - **Reset** one setting or a whole page.
  - **`engineArguments()`** turns settings into libVLC instance options. For example:
    - *Even out loud and quiet parts* → `--audio-filter=normvol`;
    - *Load subtitle files next to the video* → `--sub-autodetect-fuzzy` / `--no-sub-autodetect-file`;
    - *Skip late frames* off → `--no-drop-late-frames --no-skip-frames`.
  - **`mediaOptions()`** gives the per-item network and file buffers.
- **`Hotkeys`** (new): 45 actions with VLC 3's default keys.
  - `keys` and `labels` maps that QML binds to: shortcuts, menus and tooltips all follow a change at once.
  - `trySet()` reports a conflict instead of silently stealing a key; `assign()` takes it over.
  - Reset a single action or all of them. Changes are saved under `hotkeys/<id>`.
- **`VlcPlayer`:**
  - `engineOptions` (changing them restarts the engine in place, keeping position, tracks and delays) and `mediaOptions`;
  - `autoAdvance` and `rememberRecent`;
  - a **log file** through `libvlc_log_set`, with a chosen level of detail;
  - `availableModules()`;
  - `cancelRestore()`, so a restart that is still pending can't apply to newly opened media.
- **`Library`:** `historyEnabled`, `thumbnailsEnabled` and `watchEnabled` switches, and `clearThumbnails()`.
- **`VideoSurface::saveSnapshot`:** takes a folder and a format (PNG or JPEG).

### UI

- **Settings window** (Ctrl+P, as in VLC; also "⋯" and right-click → More settings):
  - a search box and the category list on the left;
  - the page title, *Reset this page* and ✕ on the right, then grouped sections;
  - controls aligned on the right as in `Settings - global.png`;
  - segmented buttons for two or three short choices, a dropdown otherwise;
  - accent swatches, −/+ number fields with units, folder pickers, and the library folder list (add, remove, check now).
- **Pages:**
  - **General:** theme (Dark / Light / System), accent colour, what to show at start, remember window, diagnostics log.
  - **Interface:** hide delay, on-screen messages and the key name, mini player, fullscreen on start, pause when minimised.
  - **Privacy:** history and recent-media switches; clear history, recent media and thumbnails.
  - **Controls:** keyboard shortcuts, mouse wheel (volume, seek or nothing), double-click, volume step, the four jump lengths.
  - **Playback:** resume (ask, always or never), play next automatically, repeat at start.
  - **Video:** deinterlacing, fill, snapshot folder and format.
  - **Audio:** start volume, normalisation, preferred language.
  - **Subtitles:** preferred language, subtitle files next to the video (off, exact name, name plus language, any name containing it, any file), text style (opens the sidebar).
  - **Library:** folders, watching, check at start, thumbnails.
  - **Network:** discovery, network buffer.
  - **Performance:** file buffer, skip late frames.
  - **Recording:** convert folder, stream port.
  - **Extensions:** the VLC modules this libVLC provides.
- **Keyboard shortcuts dialog** (F1, "⋯" and right-click → More settings, Settings → Controls):
  - actions grouped and searchable;
  - click a key, then press the new one: Esc cancels and Backspace removes the shortcut;
  - a key that is already used shows "S is already used by Stop", with *Use it here instead* or *Cancel*;
  - per-row reset and *Reset all to VLC's keys*.
- **Light theme:** selected chips, rows and switches use a pale tint of the accent instead of a deep shade, so text stays readable.

## Changed

- Every `Shortcut` in `Main.qml` reads its key from `Hotkeys.keys`. Menus and tooltips read theirs from `Hotkeys.labels`. Esc, Menu/Shift+F10 and Ctrl+B stay fixed.
- The jump keys use the lengths from Settings → Controls. The mouse wheel, double-click, volume step, OSD and resume prompt follow their settings.
- Theme mode, accent and hide delay come from Settings. *System* follows the desktop palette.
- The menus' *Keyboard shortcuts* and *Settings* entries are enabled.

## Tests

- `tst_units`: settings schema, values and validation, engine-argument mapping, search, hotkeys (conflicts, assign, reset, persistence).
- `tst_vlcplayer`: `settingsWiring` (the engine restarts with new options and keeps its place).
- `tst_library`: `settingsSwitches` (history, thumbnails and watching off).
- `tools/ui-check.vxs` gains section 10, Settings, which checks Ctrl+P, Light theme, accent, categories, Advanced and search. It also gains section 11, Keyboard shortcuts:
  - remaps Mute to U and checks that U mutes;
  - checks the conflict bar;
  - resets the key.
  The check now runs 58 checks.

## Files

`src/settings/AppSettings.{h,cpp}`, `src/settings/Hotkeys.{h,cpp}`, `src/engine/VlcPlayer.{h,cpp}`, `src/engine/VlcPlayerEffects.cpp`, `src/engine/VideoSurface.{h,cpp}`, `src/library/Library.{h,cpp}`, `qml/settings/SettingsWindow.qml`, `qml/settings/SettingRow.qml`, `qml/settings/ShortcutsDialog.qml`, `qml/Main.qml`, `qml/Theme.qml`, `qml/menus/*.qml`, `qml/controls/ControlBar.qml`, `qml/controls/PlayButton.qml`, `CMakeLists.txt`, `tests/*`, `tools/ui-check.vxs`, `preview/`, `README.md`, `guardrails/02`, `04`, `05`, `06`, `07`.

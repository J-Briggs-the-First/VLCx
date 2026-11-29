# 2026-11-29 — Media sidebar and per-show presets (roadmap phase 3)

VLC's *Adjustments and Effects* window, which covered half the video, is now a sidebar **beside** the picture (brief §5). It has four tabs — Playback, Video, Audio, Subtitles — laid out like `Subtitles.png`: sections, thick sliders with editable value boxes, and previews for picture and equalizer presets. Its settings can be saved as a **preset and tied to a show's folder**, so every episode starts with the right subtitle language, delay, equalizer and picture. The settings button in the bar, and **Ctrl+E** (VLC's shortcut), open it. Version 0.4.0.

## Added

### Engine: `VlcPlayer`

New file `src/engine/VlcPlayerEffects.cpp` holds the sidebar features.

- **Preferred audio and subtitle languages.** These take an ISO code (`eng`, `fr`) or a name (`Spanish`); `none` starts with subtitles off. They are applied once per item, as soon as its tracks are listed, and never override a choice the viewer makes afterwards.
- **Sleep timer.** It runs for a number of minutes or until the end of the item. When it fires it pauses; "end of item" stops even when loop is on.
- **A→B loop.** Works the way VLC's does: press once for A, again for B, a third time to clear.
- **Equalizer.** VLC's built-in presets, a preamp and 10 bands, each clamped to ±20 dB.
- **Picture adjustments.** Brightness, contrast, saturation, hue and gamma, through libVLC's adjust filter.
- **Deinterlacing.** Blend, Bob, Linear, X, Yadif, Yadif 2×, Phosphor and IVTC.
- **Media information.** Title and metadata, duration and location, plus per track: codec (with its fourcc), language, resolution, frame rate, channels, sample rate and bitrate.
- **Subtitle style.** Relative or precise size, colours, outline, bold, background box, position and font. libVLC 3 reads text options only when the engine starts, so `setSubtitleStyle()` **restarts the engine in place**. It keeps position, pause state, audio and subtitle tracks, delays, the equalizer and adjustments. `VideoSurface` re-attaches automatically through the new `engineRestarted` signal.
- **Preset settings.** `captureSettings()` and `applySettings()` cover every setting above.
- **Delays survive until playback starts.** They are kept before playback and applied on *Playing*, so a preset can set them while an item is still loading.

### Engine: `VideoSurface`

- **Rotation and mirroring.** Rotation of 0, 90, 180 or 270°, plus horizontal and vertical mirroring. These are done in the scene graph with a transform node, and snapshots include them.
- **Live preview tiles.** `previewDataUrl()` returns the current frame as a small JPEG with an adjustment applied. `applyAdjust()` mirrors the maths of VLC's `adjust.c`.
- **Geometry in presets.** Aspect ratio, crop, fill, rotation and mirroring are saved with a preset.

### Engine: `PresetStore` (new, `src/presets/`)

- Named presets, saved atomically to `presets.json` in the app data folder.
- Folder links resolve upward through parent folders, so a preset on "The Wand" covers "The Wand/S01". The closest link wins.
- Deleting a preset removes its folder links too.

### UI (`qml/sidebar/`, new)

- **Shell:** `MediaSidebar`, with a tab strip, a scrolling page and the preset bar.
- **Playback tab** (`PlaybackPage`):
  - speed slider and presets;
  - loop, shuffle and A→B;
  - sleep timer;
  - media information;
  - the phase-6 features shown as "coming later".
- **Video tab** (`VideoPage`):
  - six picture looks with live previews: Original, Vivid, Warm, Cool, Cinema, Black & white;
  - five adjustment sliders;
  - rotate and mirror, aspect, crop and fill;
  - deinterlacing.
- **Audio tab** (`AudioPage`):
  - track and preferred language;
  - delay slider (±10 s);
  - equalizer preset cards, each with a curve preview;
  - the 10-band view from `Settings - audio.png`;
  - channel mode.
- **Subtitles tab** (`SubtitlesPage`), laid out like `Subtitles.png`:
  - **Defaults:** track, preferred language, add file.
  - **Synchronization:** delay slider (±10 s) with -10 s / 0 s / +10 s labels.
  - **Appearance:** a draft of the style, then *Apply*.
- **Preset bar** (`PresetBar`): pick, save as, delete, and "Use for everything in this folder".
- **Building blocks:**
  - `SidebarSection`, `SliderSetting` (slider plus editable value; double-click the label to reset), `LabeledRow` (with ⓘ help), `ChipGroup` (segmented choice), `ColorField` (hex plus swatches), `EqCurve`;
  - `controls/VSlider` (Figma slider: soft-accent fill from an origin, accent bar handle, horizontal or vertical);
  - `controls/VTabButton`, now shared with the track popup.

### Main window

- The video and its bars now live in a "stage" that narrows when the sidebar opens.
- **Keyboard:** Ctrl+E toggles the sidebar; Esc closes it before leaving fullscreen.
- **Folder presets:** these are applied after each item starts, once per URL, so restarts and loops don't undo your later changes. The OSD names the preset.
- **Dev option:** `--panel` now also accepts `sidebar-playback`, `sidebar-video`, `sidebar-audio` and `sidebar-subtitles`.

### Tests

- `tst_units`:
  - rotated placement;
  - picture-adjust maths (identity, saturation 0, brightness, contrast 0 → mid-grey luma);
  - language matching;
  - subtitle-style options;
  - `PresetStore` (save, folder links up the tree, closest link wins, persistence, delete cascades).
- `tst_vlcplayer`:
  - preferred languages: picks French audio and Spanish subtitles, `none` turns them off, and the viewer's choice is kept;
  - A→B loop: holds playback inside [A, B] for 3 s;
  - sleep timer: both the timed and end-of-item modes;
  - equalizer, picture adjustments and deinterlacing;
  - media information (resolution, h264, track languages);
  - subtitle-style restart that keeps time, tracks, delay and EQ;
  - full capture → apply round trip.

## Changed

- The bar's settings button is no longer a placeholder. It opens the sidebar and lights while the sidebar is open.
- **Guardrails:**
  - `02`: 14 rows are now done or partial; compressor, other filters and zoom remain planned; reverse playback is blocked.
  - `04`: Ctrl+E added, plus a "Media sidebar" section.
  - `06`: backlog items 3 and 4 and the sleep timer are done.
- **README:** status, features, keyboard, `--panel`, tests, layout and roadmap.

## Fixed

- **Sleep timer.** It now uses a precise timer. A coarse `QTimer` could report more time left than was set; a test caught it.
- **Sidebar layout.**
  - The preset grids could get stuck in a layout loop ("polish loop"). They now size from the sidebar's width rather than their own.
  - `VSlider` declared its own `vertical` property, which clashed with Qt's built-in one.

## Notes

- **Verified:**
  - `ctest` passes 4/4: 17 unit cases and 20 integration cases, stable across 3 runs;
  - no QML warnings on any tab;
  - offscreen screenshots of all four tabs;
  - an end-to-end folder preset applied automatically in the real app: Spanish subtitles, +0.5 s delay, black and white, rotated 180°, with "Preset: Test show" shown and the folder link on.
- **Not verified with real input:** dragging sliders, typing values, opening the colour swatches, saving or deleting presets through the UI (the store itself is unit-tested), and how long the subtitle-style restart pauses on a real file.
- **libVLC 3 limits:**
  - Subtitle speed and duration factor (shown in `Subtitles.png`) can't be changed during playback, so they are left out.
  - Reverse playback is shown disabled.
  - The compressor, spatialiser and other filters need engine-level options; they move to Settings → Advanced (phase 5).
- **Subtitle redraw:** after switching subtitle tracks mid-line, VLC shows the new track from its next cue. A line that has already started isn't redrawn.
- **Presets** live in `~/.local/share/VLCx/VLCx/presets.json`, and move into SQLite with the library (phase 4).

## Files

- **Engine:**
  - `src/engine/VlcPlayer.{h,cpp}`, `src/engine/VlcPlayerEffects.cpp` (new), `src/engine/VideoSurface.{h,cpp}`;
  - `src/presets/PresetStore.{h,cpp}` (new).
- **QML:**
  - `qml/Main.qml`;
  - `qml/controls/{ControlBar,TrackPopup,VSlider,VTabButton}.qml`;
  - `qml/sidebar/*.qml` (new).
- **Build and tests:** `CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/tst_units.cpp`, `tests/tst_vlcplayer.cpp`
- **Docs:** `README.md`, `guardrails/02,04,06`

# 2026-11-29 — Seek-bar pictures, bookmarks and chapters, subtitle timeline, waveform (roadmap phase 6)

This covers the parts of the brief left for phase 6:

- **§2: thumbnails while seeking.** Point at the seek bar to see a picture of that moment, with its time and chapter.
- **§8: bookmarks and chapters.** Ctrl+B adds a bookmark instantly. Bookmarks and chapters are listed in the sidebar, marked on the seek bar, and Shift+N / Shift+P step through chapters.
- **§5: subtitle timeline.** The subtitle file's lines are drawn over the sound, so you can drag them into sync. A **sound waveform** can also be shown on the seek bar.

libVLC 3 offers no thumbnailer or audio-analysis API, so both use VLC itself on a second engine instance:
- frames for the pictures;
- stream output to WAV for the waveform.

Version 0.8.0.

## Added

### Engine

- **`SeekPreview`** (new, `src/library/`):
  - splits an item into 24 to 200 slots (about one every 15 s) and grabs a 192 px frame for each;
  - works coarse to fine (van der Corput order: ½, ¼, ¾, …), so a few frames already cover the whole bar;
  - the slot under the pointer jumps the queue;
  - frames are cached per file (path, size and modification time) in `~/.cache/VLCx/VLCx/seek-previews/`, so a file seen before has its pictures at once;
  - local video only. It gives up on files whose frames can't be read.
- **`Thumbnailer`:** `requestFrame(path, atMs, outFile, width, urgent)` for frames at a chosen time and width, plus `clearQueue()`.
- **`Waveform`** (new, `src/engine/`):
  - transcodes the first audio track to 8 kHz mono WAV with VLC's stream output (`#transcode{acodec=s16l…}:std{mux=wav}`). This runs faster than real time and plays nothing;
  - reduces the WAV to one peak per 50 ms on a square-root curve, so quiet speech still shows;
  - caches the peaks (about 20 bytes a second) in `~/.cache/VLCx/VLCx/waveforms/` and deletes the WAV;
  - `peaks(n)` and `range(from, to, n)` feed the seek bar and the timeline.
- **`SubtitleCues`** (new, `src/models/`):
  - reads the timing and text of SRT, WebVTT (cue settings, times without hours) and ASS/SSA (its `Format:` line, centiseconds, override tags);
  - accepts UTF-8 with or without BOM, falling back to Latin-1;
  - offers `between(from, to)` and `indexAt(ms)`.
  It only reads timing; VLC still renders the subtitles.
- **`VlcPlayer`:**
  - **Chapters:** `chapters` (from `libvlc_media_player_get_full_chapter_descriptions`; a single all-covering chapter counts as none), the current `chapter`, and `setChapter()`, `nextChapter()` and `previousChapter()`, which return names for the OSD.
  - **`subtitleFiles`:** subtitle files next to the item whose names start like it ("Film.srt", "Film.en.srt", "Film - English.ass", but not "Film 2.srt"), plus any added. The newest is listed first.
  - `seek()` and `jump()` keep the chapter current while paused, when libVLC sends no time events.
- **`Library`:** schema **v3** adds a `bookmarks` table with `bookmarks(url)`, `addBookmark()` (named "Bookmark N" by default), `renameBookmark()` and `removeBookmark()`. Changes raise their own `bookmarksChanged`, so library views don't reload.
- **Privacy:** *Clear thumbnails* also clears seek-bar pictures and waveforms.

### UI

- **Seek bar** (`SeekBar.qml`):
  - a hover card with the picture, time, and the chapter or bookmark under the pointer;
  - chapter gaps, and bookmark ticks in the accent colour;
  - with the waveform on, the bar grows to 22 px and draws the played part brighter, with an accent handle.
- **Sidebar → Playback → Bookmarks and chapters:**
  - the chapter list, with the playing chapter highlighted;
  - the bookmark list: click to jump, ✎ to rename in place, ✕ to remove;
  - *Add a bookmark here (Ctrl+B)*.
- **Sidebar → Playback → Seek bar and timeline:** waveform and pictures switches, and a link to the timeline. This replaces the "Coming later" placeholders; reverse playback stays shown as unavailable.
- **Sidebar → Subtitles → Timeline** (`SubtitleTimeline.qml`):
  - a 10 s, 20 s or 1 min window around the playhead (the wheel zooms), with second ticks;
  - line blocks over the waveform; the line showing now is filled;
  - drag sideways to change the subtitle delay (right = later);
  - *This line starts now* moves the nearest line to the playhead;
  - a file picker when there are several files;
  - an explanation, and *Add subtitle file…*, when there are none.
- **Right-click → Playback:** *Add a bookmark*, a *Bookmarks* list, a *Chapter* list, and *Next / Previous chapter*.
- **Settings → Interface → Seek bar:**
  - *Show a picture when pointing at the seek bar* (on);
  - *Show the sound on the seek bar*: Never, For music, For everything (default Never: it's a pro feature, guardrails/06).
- **Keyboard:** *Add a bookmark* (Ctrl+B), *Next chapter* (Shift+N) and *Previous chapter* (Shift+P), all remappable. Ctrl+B is no longer a fixed key.
- **Icons:** bookmark, chapters, edit, timeline.

## Changed

- The sidebar's preset bar ends with **Open Settings (Ctrl+P)**, as in `Subtitles.png`, instead of a "phase 5" note.
- **Demo media** (`tools/ui-check.sh`):
  - `redesign.mkv` has three chapters, a subtitle file with ten lines, and sound in bursts exactly where those lines are;
  - the music tracks swell and fade, so waveforms have a shape;
  - the temporary folder is removed reliably (waits for Xvfb first).

## Fixed

- `tst_library musicViews` could pass its first check before the background tag reader had read both songs of an album, then fail on the song count. Which song came first depended on file order. It now waits for the count. The race was in the test, not the app.

## Tests

- `tst_units`:
  - subtitle times and formats (SRT with BOM, CRLF and tags; WebVTT; ASS; Latin-1) and the QML type;
  - seek-preview slots and order;
  - waveform peaks from a WAV whose size field is 0.
- `tst_vlcplayer`:
  - `chaptersAndSubtitleFiles` (three named chapters made with ffmpeg; Shift+N/P; sibling matching; an added file listed first; no chapters for a plain file);
  - `waveformAndSeekPreviews` (real libVLC analysis and frames, the cache, streams skipped).
- `tst_library`: `bookmarks` (numbering, order, per item, rename, remove, kept after reopening; library views not reloaded).
- `tools/ui-check.vxs`:
  - section 12 covers Ctrl+B, hovering the seek bar for a picture, clicking to seek into a chapter, Shift+N/P, and the sidebar list (clicking a bookmark jumps);
  - section 13 covers the timeline (dragging moves every line) and the music waveform;
  - the check now runs 76 checks.

## Files

`src/library/SeekPreview.{h,cpp}`, `src/library/Thumbnailer.{h,cpp}`, `src/library/Library.{h,cpp}`, `src/engine/Waveform.{h,cpp}`, `src/engine/VlcPlayerMarks.cpp`, `src/engine/VlcPlayer.{h,cpp}`, `src/models/SubtitleCues.{h,cpp}`, `src/settings/AppSettings.cpp`, `src/settings/Hotkeys.cpp`, `qml/controls/SeekBar.qml`, `qml/controls/ControlBar.qml`, `qml/sidebar/PlaybackPage.qml`, `qml/sidebar/MarkRow.qml`, `qml/sidebar/SubtitleTimeline.qml`, `qml/sidebar/SubtitlesPage.qml`, `qml/sidebar/MediaSidebar.qml`, `qml/sidebar/PresetBar.qml`, `qml/menus/PlayerContextMenu.qml`, `qml/Icons.qml`, `qml/Main.qml`, `CMakeLists.txt`, `tests/*`, `tools/ui-check.{sh,vxs}`, `preview/`, `README.md`, `guardrails/02`, `04`, `05`, `06`, `07`.

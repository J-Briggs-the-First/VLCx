# 2026-11-29 — One title bar, accent controls, Juxtopposed's cone, shortcuts window, folder queue

Review feedback after phase 7. These changes bring VLCx closer to the Figma frames and fix one everyday annoyance.

Version 0.10.0.

## Changed

- **Play/pause** is now a rounded rectangle filled with the accent (VLC orange by default), with a dark glyph, as in `Player-1.png` and `Player-3.png`. It was light grey.
- **Seek bar:** the current-position handle is the accent, and the played part is a deep shade of it (`Theme.accentSoft`), as in her frames. With the sound waveform on, the played bars are drawn in the accent.
- **The cone is now Juxtopposed's**, replacing phase 7's two-facet cone:
  - measured from her 4K frame (`assets/Player-4.png`) and redrawn as vectors in `tools/make-icons.py`: one flat colour, a rounded tip, a middle band and a flared base, with two stripes cut as arcs that sag towards the middle;
  - all outputs regenerated: hicolor PNGs, scalable and symbolic SVGs, `.ico`, `.icns`, web favicons and manifest icons (now on the app's dark tile), and the Android adaptive icon;
  - **in the app it's a vector** (`Icons.qml` → `cone`, from `make-icons.py --qml`) **drawn in the accent colour**, so it turns pink or purple with the accent, as in her frames. `vlcx-64.png` and `vlcx-small.svg` are gone.
- **Keyboard shortcuts window**, redesigned in the Settings window's layout:
  - groups on the left with counts, plus *All shortcuts* and *Changed*;
  - search by name, and **Find by key**: press any key to see which action uses it, or that it's free;
  - keys drawn as **keycaps** (`Ctrl` `Alt` `←`);
  - **the whole row is clickable**, and Tab plus Enter works from the keyboard;
  - changed rows show an accent dot, "VLC: M" and a reset button;
  - the row being changed is highlighted and scrolled into view, and the conflict bar shows the key as a keycap;
  - *Reset all* is enabled only when something changed.

## Added

- **One bar on top: VLCx's own title bar** (`Player.png`). The window is frameless, and the top bar holds the cone, ⋯, library, the title and **minimise, maximise, fullscreen and close**:
  - drag the bar to move the window, and double-click it to maximise. The window manager does the move and resize (`startSystemMove` / `startSystemResize`), so snapping works on X11 and Wayland;
  - resize from the edges and corners (`WindowEdges.qml`); a hairline border keeps the window visible on dark desktops;
  - close turns red on hover;
  - in fullscreen, only *exit fullscreen* shows. The bar still auto-hides during playback like the bottom bar;
  - **Settings → Interface → Window → "Use VLCx's title bar"** (on) switches back to the desktop's own title bar.
- **Opening one file queues the rest of its folder** (`VlcPlayer.folderQueue`, `folderSiblings()`):
  - applies to the file dialog, drag-and-drop, *Open with*, the command line and recent media;
  - queues the other playable files **in that folder only** (not subfolders), in natural order ("Ep 2" before "Ep 10"), and starts at the chosen file;
  - **Settings → Playback → Queue → "When you open one file, queue the rest of its folder"**: *Files of the same kind* (default: videos with videos, music with music), *Everything playable*, or *Just that file*;
  - opening several files still queues exactly those. Streams and playlist files are left alone.

### Second round (same day)

- **Title bar:**
  - The title is plain text again, and **a folder button** (left, after the library button) opens the folder beside the video.
  - **Double-click** anywhere on the bar, title included, maximises or restores the window, depending on its state.
  - Drag and double-click are handled by one mouse area under the whole bar, replacing the drag and tap handlers, which a child area could swallow.
- **The pointer hides as soon as the controls hide** (over the video, during playback), not only in fullscreen.
- **↑ / ↓ change the volume** (new actions *Volume up/down (arrow key)*, changeable like every key). They're off while the library is open, where the arrows move through the list. VLC's Ctrl+↑/↓ still work.
- **Screenshots** (VLC's "snapshot", Shift+S, right-click → Video → Take a screenshot):
  - now saved to **Downloads/screenshots** by default, found per OS with `QStandardPaths::DownloadLocation`;
  - only the video picture, at full size, as shown (aspect, crop, rotation): no pointer, no controls;
  - renamed "screenshot" in menus, keys and Settings → Video → Screenshots.
- **UI check:** sections 1 and 7 now cover ↑/↓, Shift+S into Downloads/screenshots, and the folder button. The check gives the app its own Downloads folder, so nothing lands in yours, and now runs 89 checks.

## Fixed

- **QML bindings that depended on a `revision` counter only through a bare statement** (`{ revision; return … }` or `(revision, …)`) could be compiled away, so the list didn't refresh. In the shortcuts window, remapping a key didn't update the *Changed* count or the "VLC: M" hint. All 19 such bindings now use `revision >= 0 ? … : …`, which the compiler must keep. They covered the library pages, menus, pins, the seek-bar pictures, the waveform and the shortcuts window.

## Tests

- `tst_vlcplayer folderQueue`: same kind or everything, natural order, subfolders and text files left out, streams untouched; the player queues three real clips and starts on the middle one; several files queue exactly those.
- `tools/ui-check.vxs`:
  - section 11 is rewritten for the new shortcuts window (Find by key, row click, *Changed* count, conflict, Esc);
  - section 14 checks the title bar;
  - screenshots 30–41 are renumbered;
  - the check now runs 86 checks.

  Moving and maximising the window can't be checked on Xvfb, which has no window manager.

## Files

`qml/controls/PlayButton.qml`, `qml/controls/SeekBar.qml`, `qml/controls/TopBar.qml`, `qml/controls/WindowEdges.qml` (new), `qml/settings/ShortcutsDialog.qml`, `qml/Icons.qml`, `qml/Main.qml`, `qml/dialogs/AboutDialog.qml`, `qml/library/*.qml`, `qml/sidebar/SubtitleTimeline.qml`, `qml/controls/ControlBar.qml`, `src/engine/VlcPlayer.{h,cpp}`, `src/settings/AppSettings.cpp`, `tools/make-icons.py`, `resources/branding/**`, `packaging/linux/org.vlcx.VLCx.metainfo.xml`, `CMakeLists.txt`, `tests/tst_vlcplayer.cpp`, `tools/ui-check.vxs`, `preview/`, `README.md`, `guardrails/03`, `04`, `07`.
